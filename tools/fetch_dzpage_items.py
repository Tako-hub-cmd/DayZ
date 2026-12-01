#!/usr/bin/env python3
"""Holt die Gegenstandsliste von DZPage (MCP-Server, https://dzpage.com/mcp) und schreibt assets/data/items.json.

    python3 tools/fetch_dzpage_items.py

Abgerufen werden nur Kategorien, die als Loot vorkommen, jeweils mit englischem und deutschem Namen.
Zwischen den Anfragen liegt eine Pause, damit das Limit des Servers (120 Anfragen je Minute) eingehalten wird.
"""
import json, pathlib, sys, time, urllib.request

ENDPOINT = "https://dzpage.com/mcp"
PAUSE = 0.7  # Sekunden zwischen zwei Anfragen
# DZPage-Kategorie -> Kategorie im Loot-Tab (Index in profile.loot.categories)
CATEGORIES = {
    "Weapon": 0, "Attachment": 0, "Optic": 0, "Suppressor": 0,
    "Magazine": 1, "Ammo": 1, "Ammo Box": 1,
    "Medical": 2,
    "Food / Drink": 3,
    "Tool": 4, "Trap / Snare": 4, "Base Building": 4, "Container": 4,
    "Headgear": 5, "Top": 5, "Pants": 5, "Footwear": 5, "Gloves": 5, "Vest": 5,
    "Backpack": 6,
    "Vehicle Part": 7,
}
TIERS = {"Tier1": 1, "Tier2": 2, "Tier3": 3, "Tier4": 4, "Unique": 5}

counter = 0
def call(arguments):
    global counter
    counter += 1
    body = json.dumps({"jsonrpc": "2.0", "id": counter, "method": "tools/call", "params": {"name": "search_items", "arguments": arguments}}).encode()
    request = urllib.request.Request(ENDPOINT, data=body, headers={"Content-Type": "application/json", "Accept": "application/json, text/event-stream", "User-Agent": "item-list-builder/1.0"})
    for attempt in range(4):
        try:
            with urllib.request.urlopen(request, timeout=40) as response:
                text = response.read().decode("utf-8")
            break
        except Exception as error:  # Netzfehler: kurz warten, erneut versuchen
            if attempt == 3:
                raise
            time.sleep(2 ** (attempt + 1))
    payload = next(line[6:] for line in text.splitlines() if line.startswith("data: ")) if "data: " in text else text
    result = json.loads(payload)["result"]
    if result.get("isError"):
        sys.exit(f"Serverfehler: {result}")
    time.sleep(PAUSE)
    return json.loads(result["content"][0]["text"])

items = {}
for category, target in CATEGORIES.items():
    for lang in ("en", "de"):
        page, pages = 1, 1
        while page <= pages:
            data = call({"category": category, "limit": 50, "page": page, "lang": lang})
            pages = data["pages"]
            for entry in data["items"]:
                item = items.setdefault(entry["class_name"], {"class": entry["class_name"], "en": "", "de": "", "category": target, "group": category,
                                                              "tier": min((TIERS[t] for t in entry.get("loot_tiers", []) if t in TIERS), default=0),
                                                              "weight": entry.get("weight_g", 0), "size": entry.get("size", "")})
                item[lang] = entry["name"]
            page += 1
        print(f"{category:14} {lang}: {sum(1 for i in items.values() if i['group'] == category)} Einträge", flush=True)

ordered = sorted(items.values(), key=lambda i: (i["category"], i["en"].lower(), i["class"]))
target = pathlib.Path(__file__).resolve().parent.parent / "assets/data/items.json"
target.write_text(json.dumps({"source": "https://dzpage.com (MCP search_items)", "fetched": time.strftime("%Y-%m-%d"), "items": ordered}, ensure_ascii=False, separators=(",", ":")), encoding="utf-8")
print(f"{len(ordered)} Gegenstände, {counter} Anfragen -> {target}")
