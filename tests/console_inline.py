# SPDX-License-Identifier: GPL-3.0-or-later
"""Run after console_shared.py. Optionally compare the PS5 plugin cache readback."""
import argparse
import base64
import hashlib
from pathlib import Path
import zipfile

descriptor = Path("build/movian-shared-test.request").read_bytes()
parser = argparse.ArgumentParser(description=__doc__)
mode = parser.add_mutually_exclusive_group()
mode.add_argument("--paged", action="store_true", help="put the descriptor after 31 folders")
mode.add_argument("--remote-video", action="store_true", help="play a remote torrent item")
mode.add_argument("--remote", action="store_true", help="emit a remote torrent browse item")
mode.add_argument("--fetch", action="store_true", help="generate HTTP plugin instead")
parser.add_argument("readback", nargs="?", type=Path)
args = parser.parse_args()
if args.readback:
    actual = args.readback.read_bytes()
    assert actual == descriptor, "Plugin cache differs from fixture"
    descriptor = actual
# Fixed shared fixture has info as its final dictionary entry.
digest = hashlib.sha1(descriptor.split(b"4:info", 1)[1][:-1]).hexdigest()
assert digest == "2c78cbda5d3ed7020a73de701b549d792a45db6a"
print(len(descriptor), digest)
if not args.readback:
    if args.fetch:
        kind = "fetch"
        source = """
    var r = require('movian/http').request('http://192.168.10.115:48645/shared.torrent');
    if (r.statuscode !== 200) throw new Error('Unexpected HTTP status');
    var encoded = Duktape.enc('base64', r.bytes);"""
    else:
        kind = "inline"
        source = "var encoded = '%s';" % base64.b64encode(descriptor).decode("ascii")
    if args.remote_video:
        kind = "remote-video"
        source = "page.appendItem('torrent:video:http://192.168.10.115:48645/shared.torrent', 'video', {title:'Shared'});"
    elif args.remote:
        kind = "remote"
        source = "page.appendItem('torrent:browse:http://192.168.10.115:48645/shared.torrent', 'directory', {title:'Shared'});"
    else:
        source += "\n    page.redirect('torrent:browse:data:application/x-bittorrent;base64,' + encoded);"
    if args.paged:
        kind = "paged"
        source = """
    for (var i = 0; i < 31; ++i)
        page.appendItem('folder:' + i, 'directory', {title: 'Folder ' + i});
    """ + source
    plugin = f"movian-{kind}-test"
    with zipfile.ZipFile(f"build/{plugin}.zip", "w") as archive:
        archive.writestr(zipfile.ZipInfo("plugin.json"), """
{"id":"%s","type":"javascript","apiversion":2,
 "file":"plugin.js","title":"%s test","version":"1.0.0"}
""" % (plugin, kind.title()))
        archive.writestr(zipfile.ZipInfo("plugin.js"), """
require('movian/service').create('%s test', '%s:open', 'video', true);
var page = require('movian/page');
new page.Route('%s:open', function (page) {
    %s
});
""" % (kind.title(), plugin, plugin, source))
