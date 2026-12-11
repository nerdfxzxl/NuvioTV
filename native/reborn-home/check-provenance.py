"""Verify unchanged imported Legacy modules against pinned Git blob IDs."""
import hashlib
from pathlib import Path
root = Path(__file__).parent
sources = {
    "legacy/layout.c": "f46fe5fea1efa4750aef513491b6231cf9829a9b",
    "legacy/layout.h": "86004ab1dae08740cc3fd72edaa0914ec30dbb41",
    "legacy/focus.c": "934a868d53f5182025e69f0eb72e53c86f73dd18",
    "legacy/focus.h": "39fb6d24c88fd95e409c221b9538196ea624d84f",
    "legacy/anim.h": "4619c5e0389d8bc6e54ed46ce58c6afc6d8a7aff",
    "legacy/telefoneui.h": "b1072256307b81c515fbe92d7bc993f104d262ce",
    "legacy/LICENSE": "53d1f3d01864c35841739c55aeba9700657627b7"
}
for path, expected in sources.items():
    data = (root / path).read_bytes()
    actual = hashlib.sha1(b"blob " + str(len(data)).encode() + b"\0" + data).hexdigest()
    assert actual == expected, (path, expected, actual)
print("Verified pinned Legacy source blobs")
