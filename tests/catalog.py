"""Validate every shipped reference without third-party dependencies."""
import csv
import re
from pathlib import Path

root = Path("magelight/EnhancedCharacterMenu")
pack = root / "icons/Northglass"

def read(file):
    with file.open(encoding="utf-8-sig") as stream:
        return list(csv.DictReader(line for line in stream if not line.startswith("#")))

icons = read(pack / "index.csv")
assert all("tier" not in row for row in icons)
names = {row["name"] for row in icons}
files = {pack / row["file"] for row in icons}
assert len(names) == len(icons) >= 659
for path in files:
    header = path.read_bytes()[:26]
    assert header.startswith(b"\x89PNG\r\n\x1a\n") and header[25] in (4,6), path
rules = {}
for row in read(root / "rarity.csv"):
    key = re.sub("[^a-z0-9]", "", row["name"].lower())
    assert key not in rules, row
    assert row["rarity"] in "Common Uncommon Rare Epic Legendary Mythic Unclassified".split()
    rules[key] = row["rarity"]
assert rules["chillrend"] == "Legendary" and rules["ebonymail"] == "Mythic"
ids = read(root / "forms.csv")
assert len({r["plugin/localID"].lower() for r in ids}) == len(ids)
for row in ids:
    assert re.fullmatch(r".+\.(?:esm|esp|esl)/(?:[0-9A-F]{3}){1,2}", row["plugin/localID"]), row
    assert row["name"] in names, row
assert sum(row["name"] == "Chillrend" for row in ids) == 6
print(f"PASS: {len(names)} items, {len(files)} images, {len(rules)} rarity rules, {len(ids)} aliases")
