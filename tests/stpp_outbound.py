#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Paired outbound STPP bridge for PPSA99456.

The bridge relays raw TCP and generates no STPP bytes. A stdlib WebSocket
client on the control port subscribes to the live clock and waits for a
pushed unixtime change. Run with Windows py -3 so the bind address is the
LAN address the PS5 can dial.

MOVIAN_STPP_EXPECT_PEER defaults to 192.168.10.238. MOVIAN_STPP_HOLD_S and
MOVIAN_STPP_RELEASE keep the backhaul listening for the control relaunch.
MOVIAN_STPP_MODE=artwork checks the packaged PNG and request cancellation.
MOVIAN_STPP_MODE=lifecycle reconnects during cycle3-dual.mp4 and checks stale exports.
MOVIAN_STPP_MODE=logs tests live log entries and reconnect directly on the backhaul.
MOVIAN_STPP_MODE=properties follows page exports and checks selection pushes.
MOVIAN_STPP_MODE=plugin opens the offline stpp-nav fixture from Plugins and returns.
MOVIAN_STPP_MODE=nav proves OpenURL movian:plugins and Back to page:home.
MOVIAN_STPP_MODE=bool flips the Show filename extensions toggle over the live
settings model, holds it until MOVIAN_STPP_RESTORE appears (or 90 s elapse),
then restores it so settings.txt matches the pre-flip file.
MOVIAN_STPP_MODE=num flips torrent_connections (bounded 1..8) to a different
choice, proves out-of-range writes are rejected, holds until MOVIAN_STPP_RESTORE
appears (or 90 s elapse), then restores it so settings.txt matches the pre-flip file.
MOVIAN_STPP_MODE=playback opens /download0/cycle3-dual.mp4, switches AAC streams, seeks and stops.
MOVIAN_STPP_MODE=dropdown commits, cancels and restores Time format.
MOVIAN_STPP_MODE=text writes the System name string, rejects a newline, a 96-byte
value and an integer, holds until MOVIAN_STPP_RESTORE appears (or 90 s elapse),
then restores the original name. settings.txt is not part of that write.
For a restart test, use MOVIAN_STPP_TEXT_PHASE=write, restore, then check on
successive launches of a disposable profile initially named movian. The write
phase intentionally leaves the fixture saved until the restore phase.
The default mode remains the live clock proof.
"""
import base64
import hashlib
import os
import re
import select
import socket
import struct
import subprocess
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
from movian_stpp import (  # noqa: E402
    action_message,
    decode_notification,
    open_url_message,
    set_int_message,
    set_string_message,
    subscribe_message,
)

GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
EXPECT_PEER = os.environ.get("MOVIAN_STPP_EXPECT_PEER", "192.168.10.238")


class Fail(Exception):
    pass


def route_ipv4():
    command = (
        "(Find-NetRoute -RemoteIPAddress 192.168.10.238 | "
        "Where-Object { $_.IPAddress -match '^\\d+\\.\\d+\\.\\d+\\.\\d+$' } | "
        "Select-Object -First 1 -ExpandProperty IPAddress)"
    )
    output = subprocess.check_output(
        ["powershell", "-NoProfile", "-Command", command], text=True)
    address = output.strip()
    if not re.fullmatch(r"(?:\d{1,3}\.){3}\d{1,3}", address):
        raise Fail(f"route address {output!r}")
    return address


def bind_backhaul(address):
    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    for port in range(42111, 42141):
        try:
            sock.bind((address, port))
        except OSError:
            continue
        sock.listen(4)
        return sock
    sock.close()
    raise Fail("no free backhaul port from 42111")


def ws_frame(payload, opcode=2):
    mask = os.urandom(4)
    size = len(payload)
    header = bytearray([0x80 | opcode])
    if size < 126:
        header.append(0x80 | size)
    elif size < 65536:
        header.append(0x80 | 126)
        header += struct.pack(">H", size)
    else:
        header.append(0x80 | 127)
        header += struct.pack(">Q", size)
    masked = bytes(byte ^ mask[index % 4] for index, byte in enumerate(payload))
    return bytes(header) + mask + masked


def ws_send(sock, payload, opcode=2):
    sock.sendall(ws_frame(payload, opcode))


def ws_connect(port):
    sock = socket.create_connection(("127.0.0.1", port), 10)
    return ws_upgrade(sock, port)


def ws_upgrade(sock, port):
    key = base64.b64encode(os.urandom(16)).decode("ascii")
    request = (
        "GET /api/stpp HTTP/1.1\r\n"
        f"Host: 127.0.0.1:{port}\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        f"Sec-WebSocket-Key: {key}\r\n"
        "Sec-WebSocket-Version: 13\r\n\r\n"
    )
    sock.sendall(request.encode("ascii"))
    buffer = b""
    sock.settimeout(10)
    while b"\r\n\r\n" not in buffer:
        chunk = sock.recv(4096)
        if not chunk:
            raise Fail("upgrade closed")
        buffer += chunk
        if len(buffer) > 8192:
            raise Fail("upgrade too large")
    head, rest = buffer.split(b"\r\n\r\n", 1)
    if not head.startswith(b"HTTP/1.1 101 "):
        raise Fail(f"upgrade status {head[:48]!r}")
    expected = base64.b64encode(hashlib.sha1((key + GUID).encode("ascii")).digest()).decode("ascii")
    accept = ""
    for line in head.decode("latin1").split("\r\n")[1:]:
        if line.lower().startswith("sec-websocket-accept:"):
            accept = line.split(":", 1)[1].strip()
    if accept != expected:
        raise Fail("accept key mismatch")
    return sock, rest


class Frames:
    def __init__(self, sock, leftover=b""):
        self.sock = sock
        self.buffer = leftover

    def pull(self, timeout):
        self.sock.settimeout(max(0.01, timeout))
        chunk = self.sock.recv(65536)
        if not chunk:
            raise Fail("connection closed")
        self.buffer += chunk

    def frame(self, timeout):
        deadline = time.monotonic() + timeout
        while True:
            payload = self._take()
            if payload is not None:
                return payload
            remain = deadline - time.monotonic()
            if remain <= 0:
                raise TimeoutError("frame timeout")
            self.pull(remain)

    def _take(self):
        data = self.buffer
        if len(data) < 2:
            return None
        if data[0] & 0x70:
            raise Fail("reserved websocket bits")
        opcode = data[0] & 0x0F
        masked = bool(data[1] & 0x80)
        size = data[1] & 0x7F
        start = 2
        if size == 126:
            if len(data) < 4:
                return None
            size = struct.unpack(">H", data[2:4])[0]
            start = 4
        elif size == 127:
            if len(data) < 10:
                return None
            size = struct.unpack(">Q", data[2:10])[0]
            start = 10
        if masked:
            start += 4
        if len(data) < start + size:
            return None
        payload = data[start:start + size]
        if masked:
            mask = data[start - 4:start]
            payload = bytes(byte ^ mask[index % 4] for index, byte in enumerate(payload))
        self.buffer = data[start + size:]
        if opcode == 2:
            return payload
        if opcode == 8:
            raise Fail("websocket close")
        if opcode == 9:
            ws_send(self.sock, payload, 10)
            return self._take()
        if opcode in (1, 10):
            return self._take()
        raise Fail(f"websocket opcode {opcode}")


def relay(left, right, stop):
    pair = [left, right]
    for sock in pair:
        sock.setblocking(False)
    try:
        while not stop.is_set():
            readable, _, _ = select.select(pair, [], [], 0.2)
            for src in readable:
                dst = right if src is left else left
                try:
                    data = src.recv(65536)
                except BlockingIOError:
                    continue
                if not data:
                    return
                while data:
                    _, writable, _ = select.select([], [dst], [], 5)
                    if not writable:
                        return
                    try:
                        sent = dst.send(data)
                    except BlockingIOError:
                        continue
                    if sent <= 0:
                        return
                    data = data[sent:]
    finally:
        stop.set()


def accept_console(backhaul, wait_s):
    deadline = time.monotonic() + wait_s
    while time.monotonic() < deadline:
        backhaul.settimeout(min(1.0, max(0.1, deadline - time.monotonic())))
        try:
            sock, addr = backhaul.accept()
        except socket.timeout:
            continue
        if addr[0] == EXPECT_PEER:
            print(f"ACCEPTED {addr[0]}", flush=True)
            return sock
        print(f"REJECT {addr[0]}", flush=True)
        sock.close()
    raise Fail("no console connection")


def watch_extra(backhaul, extras, stop):
    while not stop.is_set():
        backhaul.settimeout(0.5)
        try:
            sock, addr = backhaul.accept()
        except socket.timeout:
            continue
        except OSError:
            return
        sock.close()
        extras.append(addr[0])
        print(f"EXTRA {addr[0]}", flush=True)


def prove_artwork(reader):
    ws_send(reader.sock, b"\x00\x03\x00")
    hello = reader.frame(10)
    if len(hello) != 19 or hello[:2] != b"\x00\x03":
        raise Fail("artwork handshake")

    def request(number):
        return ws_frame(struct.pack("<BIIII", 9, number, 0, 512, 512) + b"movian:icon")

    # Submit all three frames together so TCP buffering cannot delay cancel.
    reader.sock.sendall(request(41) + ws_frame(struct.pack("<BI", 12, 41)) + request(42))
    expected = (ROOT / "app/sce_sys/icon0.png").read_bytes()
    for number in (42, 41):
        reply = reader.frame(5)
        if reply[:14] != struct.pack("<BIHHHBBB", 10, number, 65535, 65535, 0, 0, 1, 0):
            raise Fail(f"unexpected artwork response {reply[:32]!r}")
        png = reply[14:]
        if png != expected or struct.unpack_from(">II", png, 16) != (512, 512):
            raise Fail("PNG mismatch")
        if number == 42:
            try:
                reader.frame(0.25)
            except TimeoutError:
                pass
            else:
                raise Fail("late cancelled reply")
            reader.sock.sendall(request(41))
    print(f"PASS artwork cancelled 41, received 42, reused 41, 512x512 {len(png)} bytes "
          f"sha256={hashlib.sha256(png).hexdigest()}", flush=True)


def prove(reader):
    ws_send(reader.sock, b"\x00\x03\x00")
    hello = reader.frame(10)
    if len(hello) != 19 or hello[:2] != b"\x00\x03" or hello[18] != 0:
        raise Fail(f"hello {hello[:24]!r}")
    instance = hello[2:18]
    if instance == bytes(16):
        raise Fail("zero instance id")
    print("INSTANCE " + hashlib.sha256(instance).hexdigest(), flush=True)
    ws_send(reader.sock, subscribe_message(1, 0, ["clock"]))
    directory = False
    child = None
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline and (not directory or child is None):
        event = decode_notification(reader.frame(deadline - time.monotonic()))
        if event.get("subscription") != 1:
            continue
        if event["kind"] == 5:
            directory = True
        elif event["kind"] == 6:
            refs = event.get("refs") or []
            if len(refs) != 1 or not refs[0]:
                raise Fail(f"clock children {refs}")
            child = refs[0]
    if not directory or child is None:
        raise Fail("clock directory was not pushed")
    ws_send(reader.sock, subscribe_message(2, child, []))
    first = None
    deadline = time.monotonic() + 15
    while first is None and time.monotonic() < deadline:
        event = decode_notification(reader.frame(deadline - time.monotonic()))
        if event.get("subscription") == 2 and event["kind"] == 1:
            first = event["value"]
    if first is None:
        raise Fail("missing unixtime")
    second = None
    deadline = time.monotonic() + 4
    while time.monotonic() < deadline:
        try:
            event = decode_notification(reader.frame(deadline - time.monotonic()))
        except TimeoutError:
            break
        if event.get("subscription") == 2 and event["kind"] == 1 and event["value"] != first:
            second = event["value"]
            break
    if second is None:
        raise Fail(f"unixtime stayed {first}")
    print(f"PASS outbound unixtime {first} {second}", flush=True)


def wait_page(reader, expected):
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        event = decode_notification(reader.frame(deadline - time.monotonic()))
        if event.get("subscription") != 1 or event["kind"] != 3:
            continue
        if event["value"] == expected:
            return
        raise Fail(f"page {event['value']!r} wanted {expected}")
    raise Fail(f"missing {expected}")


def current_page(reader):
    """First currentpage/url string. A late dial can already be off page:home."""
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        event = decode_notification(reader.frame(deadline - time.monotonic()))
        if event.get("subscription") == 1 and event["kind"] == 3:
            return event["value"]
    raise Fail("missing page")


def subscribe_home(reader):
    ws_send(reader.sock, b"\x00\x03\x00")
    hello = reader.frame(10)
    if len(hello) != 19 or hello[:2] != b"\x00\x03" or hello[18] != 0:
        raise Fail(f"hello {hello[:24]!r}")
    instance = hello[2:18]
    if instance == bytes(16):
        raise Fail("zero instance id")
    print("INSTANCE " + hashlib.sha256(instance).hexdigest(), flush=True)
    ws_send(reader.sock, subscribe_message(1, 0, ["navigators", "current", "currentpage", "url"]))
    wait_page(reader, "page:home")


def prove_properties(reader):
    """Follow page and row exports once, then observe selection changes."""
    subscribe_home(reader)
    nav = ["navigators", "current"]

    def receive(sid, kind):
        deadline = time.monotonic() + 8
        while time.monotonic() < deadline:
            event = decode_notification(reader.frame(deadline - time.monotonic()))
            if event["subscription"] == sid and event["kind"] == kind:
                return event.get("refs", event.get("value"))
        raise Fail(f"missing notification {sid}/{kind}")

    def directory(sid, base, path):
        ws_send(reader.sock, subscribe_message(sid, base, path))
        receive(sid, 5)
        refs = receive(sid, 6)
        if not refs or 0 in refs or len(set(refs)) != len(refs):
            raise Fail("invalid exported children")
        if receive(sid, 10) != refs[:1]:
            raise Fail("first child should be selected")
        return refs

    ws_send(reader.sock, open_url_message("settings:languages"))
    wait_page(reader, "settings:languages")
    pages = directory(2, 0, nav + ["pages"])
    page = pages[0]
    ws_send(reader.sock, subscribe_message(3, page, ["url"]))
    if receive(3, 3) != "settings:languages":
        raise Fail("selected page disagrees with currentpage")
    rows = directory(4, page, ["model", "nodes"])
    if len(rows) < 2:
        raise Fail("missing language rows")
    for sid, ref in enumerate(rows[:2], 5):
        ws_send(reader.sock, subscribe_message(sid, ref, ["metadata", "title"]))
        title = receive(sid, 3)
        if not title or (sid == 6 and title != "Time format"):
            raise Fail("unexpected row metadata")
        print("ROW", page, ref, title, flush=True)

    for name, ref in (("Down", rows[1]), ("Up", rows[0])):
        ws_send(reader.sock, action_message(0, nav + ["eventSink"], [name]))
        if receive(4, 10) != [ref]:
            raise Fail(f"wrong selection after {name}")
        print("PUSH", name, ref, flush=True)
    print("PASS live page exports and selection pushes", flush=True)


def prove_plugin(reader):
    subscribe_home(reader)
    nav = ["navigators", "current"]
    ws_send(reader.sock, open_url_message("movian:plugins"))
    wait_page(reader, "movian:plugins")

    def expect(sid, path, kind, value):
        ws_send(reader.sock, subscribe_message(sid, 0, path))
        deadline = time.monotonic() + 10
        while time.monotonic() < deadline:
            event = decode_notification(reader.frame(deadline - time.monotonic()))
            if event["subscription"] == sid and event["kind"] == kind:
                if event["value"] != value:
                    raise Fail(f"unexpected {path}")
                print("PLUGIN", value, flush=True)
                return
        raise Fail(f"missing {path}")

    expect(2, ["plugins", "nodes", "stpp-nav", "status", "installed"], 1, 1)
    uri = "movian:plugin:stpp-nav"
    ws_send(reader.sock, open_url_message(uri))
    wait_page(reader, uri)
    expect(3, nav + ["currentpage", "model", "metadata", "title"], 3, "STPP Navigation")
    for page in ("movian:plugins", "page:home"):
        ws_send(reader.sock, action_message(0, nav + ["eventSink"], ["Back"]))
        wait_page(reader, page)
    print("PASS page:home movian:plugins", uri, "movian:plugins page:home", flush=True)


def prove_nav(reader):
    subscribe_home(reader)
    ws_send(reader.sock, open_url_message("movian:plugins"))
    wait_page(reader, "movian:plugins")
    # Hold the plugins page long enough for a Remote Play frame.
    time.sleep(2)
    ws_send(reader.sock, action_message(0, ("navigators", "current", "eventSink"), ["Back"]))
    wait_page(reader, "page:home")
    time.sleep(2)
    print("PASS outbound page page:home movian:plugins page:home", flush=True)


def prove_bool(reader):
    ws_send(reader.sock, b"\x00\x03\x00")
    hello = reader.frame(10)
    if len(hello) != 19 or hello[:2] != b"\x00\x03" or hello[18] != 0:
        raise Fail(f"hello {hello[:24]!r}")
    instance = hello[2:18]
    if instance == bytes(16):
        raise Fail("zero instance id")
    print("INSTANCE " + hashlib.sha256(instance).hexdigest(), flush=True)
    ws_send(reader.sock, subscribe_message(1, 0, ["navigators", "current", "currentpage", "url"]))
    # PID 103's first push was movian:files, not page:home. Open settings from
    # whichever page is current. OpenURL is a no-op when that page is already open.
    page = current_page(reader)
    print(f"PAGE {page}", flush=True)
    if page != "settings:general":
        ws_send(reader.sock, open_url_message("settings:general"))
        wait_page(reader, "settings:general")
    # The category rows arrive as a reference vector under the page model.
    ws_send(reader.sock, subscribe_message(2, 0, ["navigators", "current", "currentpage", "model", "nodes"]))
    directory = False
    children = []
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline and not (directory and children):
        event = decode_notification(reader.frame(deadline - time.monotonic()))
        if event.get("subscription") != 2:
            continue
        if event["kind"] == 5:
            directory = True
        elif event["kind"] == 6:
            children = event.get("refs") or []
    if not directory or not children:
        raise Fail("settings nodes were not pushed")
    # Identify the Show filename extensions row by its metadata title.
    rows = {}
    sid = 3
    for ref in children:
        ws_send(reader.sock, subscribe_message(sid, ref, ["metadata", "title"]))
        rows[sid] = ref
        sid += 1
    titles = {}
    target = None
    deadline = time.monotonic() + 15
    while len(titles) < len(children) and time.monotonic() < deadline:
        event = decode_notification(reader.frame(deadline - time.monotonic()))
        sub = event.get("subscription")
        if sub not in rows or event["kind"] != 3:
            continue
        titles[sub] = event["value"]
        if event["value"] == "Show filename extensions":
            target = rows[sub]
    if target is None:
        raise Fail("missing Show filename extensions row")
    # The row's value is the live toggle; flip it, hold, then restore it.
    value_sid = sid
    ws_send(reader.sock, subscribe_message(value_sid, target, ["value"]))
    first = None
    deadline = time.monotonic() + 8
    while first is None and time.monotonic() < deadline:
        event = decode_notification(reader.frame(deadline - time.monotonic()))
        if event.get("subscription") == value_sid and event["kind"] == 1:
            first = event["value"]
    if first not in (0, 1):
        raise Fail(f"value {first!r}")
    other = 1 - first
    ws_send(reader.sock, set_int_message(target, ["value"], other))
    flipped = None
    deadline = time.monotonic() + 8
    while flipped is None and time.monotonic() < deadline:
        try:
            event = decode_notification(reader.frame(deadline - time.monotonic()))
        except TimeoutError:
            break
        if (event.get("subscription") == value_sid and event["kind"] == 1
                and event["value"] == other):
            flipped = other
    if flipped is None:
        raise Fail(f"value stayed {first}")
    print(f"FLIP show_extensions {first} {other}", flush=True)
    # Hold the flipped value while the operator captures settings.txt. The 90 s
    # gate is the restore path: even without the signal file the toggle flips back.
    restore = os.environ.get("MOVIAN_STPP_RESTORE", "")
    deadline = time.monotonic() + 90
    while time.monotonic() < deadline and not (restore and os.path.exists(restore)):
        time.sleep(0.2)
    ws_send(reader.sock, set_int_message(target, ["value"], first))
    restored = None
    deadline = time.monotonic() + 8
    while restored is None and time.monotonic() < deadline:
        try:
            event = decode_notification(reader.frame(deadline - time.monotonic()))
        except TimeoutError:
            break
        if (event.get("subscription") == value_sid and event["kind"] == 1
                and event["value"] == first):
            restored = first
    if restored is None:
        raise Fail(f"restore stayed {other}")
    print(f"PASS outbound bool show_extensions {first} {other} {first}", flush=True)


def prove_num(reader):
    """Prove numeric torrent_connections setting with bounds enforcement."""
    ws_send(reader.sock, b"\x00\x03\x00")
    hello = reader.frame(10)
    if len(hello) != 19 or hello[:2] != b"\x00\x03" or hello[18] != 0:
        raise Fail(f"hello {hello[:24]!r}")
    instance = hello[2:18]
    if instance == bytes(16):
        raise Fail("zero instance id")
    print("INSTANCE " + hashlib.sha256(instance).hexdigest(), flush=True)
    ws_send(reader.sock, subscribe_message(1, 0, ["navigators", "current", "currentpage", "url"]))
    page = current_page(reader)
    print(f"PAGE {page}", flush=True)
    if page != "settings:bittorrent":
        ws_send(reader.sock, open_url_message("settings:bittorrent"))
        wait_page(reader, "settings:bittorrent")
    ws_send(reader.sock, subscribe_message(2, 0, ["navigators", "current", "currentpage", "model", "nodes"]))
    directory = False
    children = []
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline and not (directory and children):
        event = decode_notification(reader.frame(deadline - time.monotonic()))
        if event.get("subscription") != 2:
            continue
        if event["kind"] == 5:
            directory = True
        elif event["kind"] == 6:
            children = event.get("refs") or []
    if not directory or not children:
        raise Fail("settings nodes were not pushed")
    rows = {}
    sid = 3
    for ref in children:
        ws_send(reader.sock, subscribe_message(sid, ref, ["metadata", "title"]))
        rows[sid] = ref
        sid += 1
    titles = {}
    target = None
    deadline = time.monotonic() + 15
    while len(titles) < len(children) and time.monotonic() < deadline:
        event = decode_notification(reader.frame(deadline - time.monotonic()))
        sub = event.get("subscription")
        if sub not in rows or event["kind"] != 3:
            continue
        titles[sub] = event["value"]
        if event["value"] == "Max number of connections":
            target = rows[sub]
    if target is None:
        raise Fail("missing Max number of connections row")
    value_sid = sid
    ws_send(reader.sock, subscribe_message(value_sid, target, ["value"]))
    first = None
    deadline = time.monotonic() + 8
    while first is None and time.monotonic() < deadline:
        event = decode_notification(reader.frame(deadline - time.monotonic()))
        if event.get("subscription") == value_sid and event["kind"] == 1:
            first = event["value"]
    if first is None or first < 0 or first > 7:
        raise Fail(f"value {first!r} out of range 0..7")
    other = 2 if first == 6 else 6
    ws_send(reader.sock, set_int_message(target, ["value"], other))
    flipped = None
    deadline = time.monotonic() + 8
    while flipped is None and time.monotonic() < deadline:
        try:
            event = decode_notification(reader.frame(deadline - time.monotonic()))
        except TimeoutError:
            break
        if (event.get("subscription") == value_sid and event["kind"] == 1
                and event["value"] == other):
            flipped = other
    if flipped is None:
        raise Fail(f"value stayed {first}")
    print(f"FLIP torrent_connections {first+1} {other+1}", flush=True)
    ws_send(reader.sock, set_int_message(target, ["value"], -1))
    ws_send(reader.sock, set_int_message(target, ["value"], 8))
    ws_send(reader.sock, set_int_message(target, ["value"], 2147483647))
    deadline = time.monotonic() + 2
    while time.monotonic() < deadline:
        try:
            event = decode_notification(reader.frame(deadline - time.monotonic()))
        except TimeoutError:
            break
        if (event.get("subscription") == value_sid and event["kind"] == 1
                and event["value"] != other):
            raise Fail(f"bounds rejected: got {event['value']} expected {other}")
    print(f"BOUNDS held {other+1} rejected=-1,8,2147483647", flush=True)
    restore = os.environ.get("MOVIAN_STPP_RESTORE", "")
    deadline = time.monotonic() + 90
    while time.monotonic() < deadline and not (restore and os.path.exists(restore)):
        time.sleep(0.2)
    ws_send(reader.sock, set_int_message(target, ["value"], first))
    restored = None
    deadline = time.monotonic() + 8
    while restored is None and time.monotonic() < deadline:
        try:
            event = decode_notification(reader.frame(deadline - time.monotonic()))
        except TimeoutError:
            break
        if (event.get("subscription") == value_sid and event["kind"] == 1
                and event["value"] == first):
            restored = first
    if restored is None:
        raise Fail(f"restore stayed {other}")
    print(f"PASS outbound num torrent_connections {first+1} {other+1} {first+1}", flush=True)


def settings_row(reader, url, title):
    ws_send(reader.sock, b"\x00\x03\x00")
    hello = reader.frame(10)
    if len(hello) != 19 or hello[:2] != b"\x00\x03" or hello[18] != 0:
        raise Fail(f"hello {hello[:24]!r}")
    instance = hello[2:18]
    if instance == bytes(16):
        raise Fail("zero instance id")
    print("INSTANCE " + hashlib.sha256(instance).hexdigest(), flush=True)
    ws_send(reader.sock, subscribe_message(1, 0, ["navigators", "current", "currentpage", "url"]))
    page = current_page(reader)
    print(f"PAGE {page}", flush=True)
    if page != url:
        ws_send(reader.sock, open_url_message(url))
        wait_page(reader, url)
    ws_send(reader.sock, subscribe_message(2, 0, ["navigators", "current", "currentpage", "model", "nodes"]))
    directory = False
    children = []
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline and not (directory and children):
        event = decode_notification(reader.frame(deadline - time.monotonic()))
        if event.get("subscription") != 2:
            continue
        if event["kind"] == 5:
            directory = True
        elif event["kind"] == 6:
            children = event.get("refs") or []
    if not directory or not children:
        raise Fail("settings nodes were not pushed")
    rows = {}
    sid = 3
    for ref in children:
        ws_send(reader.sock, subscribe_message(sid, ref, ["metadata", "title"]))
        rows[sid] = ref
        sid += 1
    titles = {}
    target = None
    deadline = time.monotonic() + 15
    while len(titles) < len(children) and time.monotonic() < deadline:
        event = decode_notification(reader.frame(deadline - time.monotonic()))
        sub = event.get("subscription")
        if sub not in rows or event["kind"] != 3:
            continue
        titles[sub] = event["value"]
        if event["value"] == title:
            target = rows[sub]
    if target is None:
        raise Fail(f"missing {title} row")
    return target, sid


def prove_playback(reader):
    """Use a fresh 18 s cycle3-dual.mp4 with video 0 and AAC streams 1 and 2."""
    ws_send(reader.sock, b"\x00\x03\x00")
    hello = reader.frame(10)
    if len(hello) != 19 or hello[:2] != b"\x00\x03" or hello[18] or not any(hello[2:18]):
        raise Fail("bad STPP hello")
    ws_send(reader.sock, subscribe_message(1, 0, ["navigators", "current", "currentpage", "url"]))
    wait_page(reader, "page:home")
    ws_send(reader.sock, open_url_message("movian:title"))
    wait_page(reader, "movian:files")
    media = ["media", "current"]
    state = {}

    def wait(label, condition):
        deadline = time.monotonic() + 6
        while not condition():
            event = decode_notification(reader.frame(deadline - time.monotonic()))
            sid = event["subscription"]
            if sid in (2, 3, 4, 5):
                state[sid] = event.get("value")
        print(label, state, flush=True)

    def action(name):
        ws_send(reader.sock, action_message(0, media + ["eventSink"], [name]))

    for sid, prop in enumerate(("type", "playstatus", "audioStream", "currenttime"), 2):
        ws_send(reader.sock, subscribe_message(sid, 0, media + [prop]))
    wait("idle", lambda: len(state) == 4 and state[2] == "" and state[4] == -1)
    ws_send(reader.sock, open_url_message("/download0/cycle3-dual.mp4"))
    try:
        wait("playing", lambda: state[2] == "video" and state[3] == "play"
             and state[4] == 1 and state[5] >= 0.4)
        ws_send(reader.sock, set_int_message(0, media + ["audioStream"], 2))
        wait("switched", lambda: state[4] == 2 and state[5] >= 2.5)
        action("SeekBackward")
        wait("seek", lambda: 0 <= state[5] < 1)
        after = state[5]
        wait("resumed", lambda: state[5] >= after + 1 and state[4] == 2 and state[3] == "play")
    finally:
        action("Stop")
    wait("stopped", lambda: state[2] == "" and state[4] == -1)
    print("PASS playback audio switch, seek and stop", flush=True)


def prove_dropdown(reader):
    """Drive the local Time format menu and compare its draft and committed properties."""
    target, sid = settings_row(reader, "settings:languages", "Time format")
    pending = {}

    def subscribe(offset, path):
        ws_send(reader.sock, subscribe_message(sid + offset, target, path))

    def receive(sub, kind):
        key = (sub, kind)
        deadline = time.monotonic() + 8
        while not pending.get(key):
            event = decode_notification(reader.frame(deadline - time.monotonic()))
            tag = (event["subscription"], event["kind"])
            pending.setdefault(tag, []).append(event.get("refs", event.get("value")))
        return pending[key].pop(0)

    def action(name):
        ws_send(reader.sock, action_message(0, ("navigators", "current", "eventSink"), [name]))

    def expect(actual, expected):
        if actual != expected:
            raise Fail(f"dropdown expected {expected!r}, received {actual!r}")

    def committed(index):
        expect(receive(sid, 1), index)
        expect(receive(sid + 1, 3), labels[index])
        expect(receive(sid + 2, 10), [options[index]])

    def choose(start, finish):
        action("Activate")
        expect(receive(sid + 3, 1), start)
        action("Up" if start else "Down")
        expect(receive(sid + 3, 1), 1 - start)
        action(finish)
        expect(receive(sid + 3, 1), -1)
        print(f"{finish} preview {labels[1-start]}", flush=True)

    labels = ["24 Hour", "12 Hour"]
    for offset, path in enumerate([["value"], ["current", "title"], ["options"], ["preview"]]):
        subscribe(offset, path)
    options = receive(sid + 2, 6)
    expect(len(options), 2)
    expect(receive(sid + 3, 1), -1)
    first = receive(sid, 1)
    if first not in (0, 1):
        raise Fail("invalid clock setting")
    expect(receive(sid + 1, 3), labels[first])
    expect(receive(sid + 2, 10), [options[first]])
    action("Down")
    expect(receive(2, 10), [target])
    other = 1 - first
    try:
        choose(first, "Activate")
        committed(other)
        choose(other, "Back")
        # Fresh subscriptions check the state after Back even without a change event.
        subscribe(4, ["current", "title"])
        subscribe(5, ["value"])
        expect(receive(sid + 4, 3), labels[other])
        expect(receive(sid + 5, 1), other)
        print(f"Back retained {labels[other]}", flush=True)
        choose(other, "Activate")
        committed(first)
    except Exception:
        ws_send(reader.sock, set_int_message(target, ["value"], first))
        raise
    print(f"PASS dropdown restored {labels[first]}", flush=True)


def prove_text(reader):
    """Prove UTF-8 system_name write, rejection, and restore."""
    target, sid = settings_row(reader, "settings:network", "System name")
    value_sid = sid
    ws_send(reader.sock, subscribe_message(value_sid, target, ["value"]))
    origin = None
    deadline = time.monotonic() + 8
    while origin is None and time.monotonic() < deadline:
        event = decode_notification(reader.frame(deadline - time.monotonic()))
        if (event.get("subscription") == value_sid and event["kind"] == 3
                and event.get("string_kind") == 0):
            origin = event["value"]
    if not isinstance(origin, str):
        raise Fail(f"value {origin!r}")
    cafe = "ps5-caf\u00e9-\u044f"
    phase = os.environ.get("MOVIAN_STPP_TEXT_PHASE", "")
    if phase not in ("", "write", "restore", "check"):
        raise Fail("unknown text phase")
    if phase and origin != (cafe if phase == "restore" else "movian"):
        raise Fail("unexpected persisted system name")
    if phase == "check":
        print("PASS restored system_name after restart", flush=True)
        return
    if phase == "restore":
        print("PASS UTF-8 system_name after restart", flush=True)
        restore_name(reader, target, value_sid, "movian", cafe)
        return
    fixture = "ps5-text-\u044f" if origin == cafe else cafe
    ws_send(reader.sock, set_string_message(target, ["value"], fixture))
    flipped = None
    deadline = time.monotonic() + 8
    while flipped is None and time.monotonic() < deadline:
        try:
            event = decode_notification(reader.frame(deadline - time.monotonic()))
        except TimeoutError:
            break
        if (event.get("subscription") == value_sid and event["kind"] == 3
                and event["value"] == fixture):
            flipped = fixture
    if flipped is None:
        raise Fail(f"value stayed {origin!r}")
    print(f"FLIP system_name {origin} {fixture}", flush=True)
    ws_send(reader.sock, set_string_message(target, ["value"], "bad\nname"))
    ws_send(reader.sock, set_string_message(target, ["value"], "") + b"\xed\xa0\x80")
    ws_send(reader.sock, set_string_message(target, ["value"], "a" * 96))
    ws_send(reader.sock, set_int_message(target, ["value"], 1))
    deadline = time.monotonic() + 2
    while time.monotonic() < deadline:
        try:
            event = decode_notification(reader.frame(deadline - time.monotonic()))
        except TimeoutError:
            break
        if (event.get("subscription") == value_sid and event["kind"] == 3
                and event["value"] != fixture):
            raise Fail(f"reject changed value to {event['value']!r}")
    print(f"REJECT held {fixture} rejected=lf,96,int,surrogate", flush=True)
    if phase == "write":
        print("Saved fixture for restart, restore phase required", flush=True)
        return
    restore = os.environ.get("MOVIAN_STPP_RESTORE", "")
    deadline = time.monotonic() + 90
    while time.monotonic() < deadline and not (restore and os.path.exists(restore)):
        time.sleep(0.2)
    restore_name(reader, target, value_sid, origin, fixture)


def restore_name(reader, target, value_sid, origin, fixture):
    ws_send(reader.sock, set_string_message(target, ["value"], origin))
    restored = None
    deadline = time.monotonic() + 8
    while restored is None and time.monotonic() < deadline:
        try:
            event = decode_notification(reader.frame(deadline - time.monotonic()))
        except TimeoutError:
            break
        if (event.get("subscription") == value_sid and event["kind"] == 3
                and event["value"] == origin):
            restored = origin
    if restored is None:
        raise Fail(f"restore stayed {fixture!r}")
    print(f"PASS outbound text system_name {origin} {fixture} {origin}", flush=True)


def log_session(sock, expected):
    reader = Frames(*ws_upgrade(sock, sock.getsockname()[1]))
    ws_send(sock, b"\x00\x03\x00")
    hello = reader.frame(10)
    if len(hello) != 19 or hello[:2] != b"\x00\x03" or hello[2:18] == bytes(16):
        raise Fail("log session handshake")
    ws_send(sock, subscribe_message(1, 0, ["navigators", "current", "currentpage", "url"]))
    page = current_page(reader)
    if expected == "page:home" and page == "movian:plugins":
        ws_send(sock, action_message(0, ("navigators", "current", "eventSink"), ["Back"]))
        wait_page(reader, expected)
    elif page != expected:
        raise Fail("unexpected starting page")
    ws_send(sock, subscribe_message(2, 0, ["logbuffer"]))
    return reader


def log_vector(reader):
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        event = decode_notification(reader.frame(deadline - time.monotonic()))
        if event["subscription"] == 2 and event["kind"] == 6 and event["refs"]:
            return event["refs"]
    raise Fail("missing log additions")


def page_entry(reader, ref, page):
    fields = ("prefix", "severity", "message", "sequence")
    for sid, field in enumerate(fields, 3):
        ws_send(reader.sock, subscribe_message(sid, ref, [field]))
    values = {}
    deadline = time.monotonic() + 10
    while len(values) < 4 and time.monotonic() < deadline:
        event = decode_notification(reader.frame(deadline - time.monotonic()))
        sid = event["subscription"]
        if 3 <= sid <= 6:
            values[sid] = event.get("value")
    if (values.get(3) != "PS5" or values.get(4) != 1
            or not str(values.get(5)).endswith(" [stpp] page url=" + page)
            or not isinstance(values.get(6), str) or not values[6].isdecimal()):
        print("fields", values.get(3), values.get(4), values.get(6),
              "page match", str(values.get(5)).endswith(" [stpp] page url=" + page), flush=True)
        raise Fail("unexpected log fields for " + page)
    print("ENTRY", values[6], values[3], values[4], values[5], flush=True)
    return int(values[6])


def prove_lifecycle(backhaul, wait_s):
    media = ["media", "current"]

    def observe(reader, subscriptions):
        for sid, base, path in subscriptions:
            ws_send(reader.sock, subscribe_message(sid, base, path))

    def until(reader, state, ready):
        deadline = time.monotonic() + 8
        while not ready():
            event = decode_notification(reader.frame(deadline - time.monotonic()))
            sid = event["subscription"]
            if sid in (3, 4, 5, 6, 7):
                state[sid] = event.get("value")

    playback = [(3, 0, media + ['playstatus']), (4, 0, media + ['currenttime']),
                (7, 0, media + ['type'])]
    with accept_console(backhaul, wait_s) as sock:
        time.sleep(0.6)
        reader = log_session(sock, "page:home")
        old = log_vector(reader)[-1]
        observe(reader, playback + [(5, old, ["sequence"])])
        state = {}
        until(reader, state, lambda: len(state) == 4)
        seq = state[5]
        if not isinstance(seq, str) or not seq.isdecimal():
            raise Fail("missing original sequence")
        ws_send(sock, open_url_message("movian:title"))
        wait_page(reader, "movian:files")
        ws_send(sock, open_url_message("/download0/cycle3-dual.mp4"))
        until(reader, state, lambda: state[3] == "play" and state[4] >= 1)
        before = state[4]
        disconnected = time.monotonic()
        print("disconnect", old, seq, before, flush=True)
    with accept_console(backhaul, 25) as sock:
        reader = Frames(*ws_upgrade(sock, sock.getsockname()[1]))
        ws_send(sock, b"\x00\x03\x00")
        hello = reader.frame(10)
        if len(hello) != 19 or hello[:2] != b"\x00\x03":
            raise Fail("reconnect handshake")
        try:
            ws_send(sock, subscribe_message(2, 0, ["logbuffer"]))
            refs = log_vector(reader)
            if old in refs:
                raise Fail("recycled reference")
            state = {}
            observe(reader, playback + [(5, old, ["sequence"]), (6, refs[-1], ["sequence"])])
            until(reader, state, lambda: len(state) == 5)
            print("reconnected", refs[-1], state, flush=True)
            if (state[5] is not None or not isinstance(state[6], str)
                    or int(state[6]) < int(seq) or state[3] != "play"
                    or state[7] != "video" or state[4] < before):
                raise Fail("stale or fresh reference, or playback discontinuity")
            # The first snapshot may be cached while the server is disconnected.
            # Require catch-up to wall time and another second of pushed progress.
            until(reader, state, lambda: state[4] > before)
            after = state[4]
            elapsed = time.monotonic() - disconnected
            print("caught up", after, "elapsed", elapsed, flush=True)
            if abs(after - before - elapsed) > 0.8:
                raise Fail("playback did not track elapsed time")
            until(reader, state, lambda: state[4] >= after + 1 and state[3] == "play")
            print("advanced", state[4], flush=True)
        finally:
            ws_send(sock, action_message(0, media + ["eventSink"], ["Stop"]))
        until(reader, state, lambda: state[7] == "")
        print("PASS lifecycle, stopped", state[3], flush=True)
        extras = []
        threading.Thread(target=watch_extra, args=(backhaul, extras, threading.Event()),
                         daemon=True).start()
        return hold_open(extras)


def prove_logs(backhaul, wait_s):
    back = action_message(0, ("navigators", "current", "eventSink"), ["Back"])
    with accept_console(backhaul, wait_s) as sock:
        # Allow the first periodic snapshot to replace the pre-connect graph.
        time.sleep(0.6)
        reader = log_session(sock, "page:home")
        initial = log_vector(reader)
        ws_send(sock, open_url_message("movian:plugins"))
        ref = log_vector(reader)[-1]
        if ref in initial:
            raise Fail("expected a new log reference")
        last = page_entry(reader, ref, "movian:plugins")
        # Intentionally miss two log updates while watching the page independently.
        ws_send(sock, struct.pack("<BI", 2, 2))
        ws_send(sock, back)
        wait_page(reader, "page:home")
        ws_send(sock, open_url_message("movian:plugins"))
        wait_page(reader, "movian:plugins")
    with accept_console(backhaul, 25) as sock:
        reader = log_session(sock, "movian:plugins")
        refs = log_vector(reader)
        if len(refs) < 3:
            raise Fail("missing retained entries")
        newest = page_entry(reader, refs[-1], "movian:plugins")
        if newest != last + 2 or page_entry(reader, refs[-2], "page:home") != last + 1:
            raise Fail("missed sequence not recovered")
        if page_entry(reader, refs[-3], "movian:plugins") != last:
            raise Fail("sequence changed across reconnect")
        ws_send(sock, back)
        wait_page(reader, "page:home")
        print(f"PASS logbuffer gap {last} -> {newest}, recovered {last+1}", flush=True)
        extras = []
        threading.Thread(target=watch_extra, args=(backhaul, extras, threading.Event()),
                         daemon=True).start()
        return hold_open(extras)


def hold_open(extras):
    release = os.environ.get("MOVIAN_STPP_RELEASE", "")
    try:
        seconds = float(os.environ.get("MOVIAN_STPP_HOLD_S", "0"))
    except ValueError:
        seconds = 0
    if seconds <= 0 and not release:
        return 0
    print("HOLDING", flush=True)
    deadline = time.monotonic() + (seconds if seconds > 0 else 300)
    while time.monotonic() < deadline:
        if release and os.path.exists(release):
            print("RELEASE", flush=True)
            break
        time.sleep(0.2)
    else:
        if release:
            print("FAIL hold timeout", flush=True)
            return 1
    if EXPECT_PEER in extras:
        print("FAIL second console connection", flush=True)
        return 2
    return 0


def main():
    wait_s = float(os.environ.get("MOVIAN_STPP_WAIT_S", "120"))
    address = route_ipv4()
    backhaul = bind_backhaul(address)
    if os.environ.get("MOVIAN_STPP_MODE") in ("logs", "lifecycle"):
        print(f"BACKHAUL {address}:{backhaul.getsockname()[1]}", flush=True)
        if os.environ['MOVIAN_STPP_MODE'] == 'lifecycle':
            return prove_lifecycle(backhaul, wait_s)
        return prove_logs(backhaul, wait_s)
    control = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    control.bind(("127.0.0.1", 0))
    control.listen(1)
    print(f"CONTROL {control.getsockname()[1]}", flush=True)
    print(f"BACKHAUL {address}:{backhaul.getsockname()[1]}", flush=True)
    console = accept_console(backhaul, wait_s)
    extras = []
    watch_stop = threading.Event()
    threading.Thread(target=watch_extra, args=(backhaul, extras, watch_stop), daemon=True).start()
    accepted = []
    def accept_control():
        control.settimeout(20)
        sock, _addr = control.accept()
        accepted.append(sock)
    threading.Thread(target=accept_control, daemon=True).start()
    relay_stop = threading.Event()
    def relay_when_ready():
        try:
            deadline = time.monotonic() + 20
            while not accepted and time.monotonic() < deadline and not relay_stop.is_set():
                time.sleep(0.01)
            if accepted:
                relay(console, accepted[0], relay_stop)
        except OSError as error:
            print(f"FAIL relay {error}", flush=True)
            relay_stop.set()
    threading.Thread(target=relay_when_ready, daemon=True).start()
    client, leftover = ws_connect(control.getsockname()[1])
    try:
        mode = os.environ.get("MOVIAN_STPP_MODE", "")
        if mode == "artwork":
            prove_artwork(Frames(client, leftover))
        elif mode == "properties":
            prove_properties(Frames(client, leftover))
        elif mode == "plugin":
            prove_plugin(Frames(client, leftover))
        elif mode == "nav":
            prove_nav(Frames(client, leftover))
        elif mode == "bool":
            prove_bool(Frames(client, leftover))
        elif mode == "num":
            prove_num(Frames(client, leftover))
        elif mode == "playback":
            prove_playback(Frames(client, leftover))
        elif mode == "dropdown":
            prove_dropdown(Frames(client, leftover))
        elif mode == "text":
            prove_text(Frames(client, leftover))
        else:
            prove(Frames(client, leftover))
        # Leave this socket open until the hold ends so the title does not redial.
        return hold_open(extras)
    finally:
        relay_stop.set()
        watch_stop.set()
        client.close()


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Fail as error:
        print(f"FAIL {error}", flush=True)
        raise SystemExit(1)
    except (TimeoutError, OSError, ValueError) as error:
        print(f"FAIL {error}", flush=True)
        raise SystemExit(1)
