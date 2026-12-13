# SPDX-License-Identifier: GPL-3.0-or-later
"""Run after console_shared.py. Optionally compare the PS5 plugin cache readback."""
import base64
import hashlib
from pathlib import Path
import sys
import zipfile

descriptor = Path("build/movian-shared-test.request").read_bytes()
if len(sys.argv) == 2:
    actual = Path(sys.argv[1]).read_bytes()
    assert actual == descriptor, "Plugin cache differs from fixture"
    descriptor = actual
# Fixed shared fixture has info as its final dictionary entry.
digest = hashlib.sha1(descriptor.split(b"4:info", 1)[1][:-1]).hexdigest()
assert digest == "2c78cbda5d3ed7020a73de701b549d792a45db6a"
print(len(descriptor), digest)
if len(sys.argv) == 1:
    encoded = base64.b64encode(descriptor).decode("ascii")
    with zipfile.ZipFile("build/movian-inline-test.zip", "w") as archive:
        archive.writestr(zipfile.ZipInfo("plugin.json"), """
{"id":"movian-inline-test","type":"javascript","apiversion":2,
 "file":"plugin.js","title":"Inline test","version":"1.0.0"}
""")
        archive.writestr(zipfile.ZipInfo("plugin.js"), """
require('movian/service').create('Inline test', 'movian-inline-test:open', 'video', true);
var page = require('movian/page');
new page.Route('movian-inline-test:open', function (page) {
    page.redirect('torrent:browse:data:application/x-bittorrent;base64,%s');
});
""" % encoded)
