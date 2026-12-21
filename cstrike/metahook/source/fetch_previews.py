import os
import sys
import json
import urllib.request
import urllib.parse
from PIL import Image

MAPS_TO_SEARCH = {
    "css_dust2night_go": ["dust2 night 1.6", "dust2night", "dust2 night"],
    "css_mirage_go": ["mirage go 1.6", "css mirage go", "mirage csgo 1.6", "mirage"],
    "css_overpass": ["overpass 1.6", "css overpass", "overpass"],
    "de_inferno": ["de_inferno 1.6", "inferno 1.6", "inferno"],
    "de_ancient_csgo": ["ancient csgo 1.6", "ancient 1.6", "ancient"],
    "de_dust2": ["de_dust2 1.6", "dust2 1.6", "dust2"],
    "css_nuke_winter": ["nuke winter 1.6", "nuke snow 1.6", "nuke"],
    "de_mirage": ["de_mirage 1.6", "mirage 1.6", "mirage"],
    "css_inferno": ["css inferno 1.6", "inferno css 1.6", "inferno"],
    "css_cbble": ["cbble 1.6", "cobble 1.6", "cbble"],
    "css_trainwinter_go": ["train winter 1.6", "train snow 1.6", "train 1.6"],
    "de_bank_csgo": ["bank csgo 1.6", "bank 1.6", "bank"],
    "css_miragewinter_go": ["mirage winter 1.6", "mirage snow 1.6", "mirage winter"],
    "cs_mansion": ["cs_mansion 1.6", "mansion 1.6", "cs_mansion"],
    "de_westwood": ["de_westwood 1.6", "westwood 1.6", "westwood"]
}

OUTPUT_DIR = r"C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\maps"
os.makedirs(OUTPUT_DIR, exist_ok=True)

def search_gamebanana(query):
    try:
        encoded = urllib.parse.quote(query)
        url = f"https://gamebanana.com/apiv11/Util/Search/Results?_sSearchString={encoded}"
        req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
        with urllib.request.urlopen(req, timeout=10) as resp:
            data = json.loads(resp.read().decode("utf-8"))
            records = data.get("_aRecords", [])
            for r in records:
                media = r.get("_aPreviewMedia", {})
                images = media.get("_aImages", [])
                for img in images:
                    base = img.get("_sBaseUrl")
                    f530 = img.get("_sFile530") or img.get("_sFile")
                    if base and f530:
                        return f"{base}/{f530}"
    except Exception as e:
        print(f"Error searching '{query}': {e}")
    return None

def process_and_save(img_url, out_path):
    try:
        req = urllib.request.Request(img_url, headers={"User-Agent": "Mozilla/5.0"})
        with urllib.request.urlopen(req, timeout=15) as resp:
            img = Image.open(resp)
            img = img.convert("RGB")
            # Resize keeping aspect ratio, crop center to 16:9 (384x216)
            target_w, target_h = 384, 216
            orig_w, orig_h = img.size
            scale = max(target_w / orig_w, target_h / orig_h)
            new_w, new_h = int(orig_w * scale), int(orig_h * scale)
            img = img.resize((new_w, new_h), Image.Resampling.LANCZOS)
            left = (new_w - target_w) // 2
            top = (new_h - target_h) // 2
            img = img.crop((left, top, left + target_w, top + target_h))
            img.save(out_path, "PNG")
            print(f"[OK] Saved {out_path} from {img_url}")
            return True
    except Exception as e:
        print(f"Failed to process {img_url}: {e}")
        return False

for map_name, queries in MAPS_TO_SEARCH.items():
    out_file = os.path.join(OUTPUT_DIR, f"{map_name}.png")
    if os.path.exists(out_file) and os.path.getsize(out_file) > 1000:
        print(f"[SKIP] {map_name} already exists.")
        continue
    
    found_url = None
    for q in queries:
        found_url = search_gamebanana(q)
        if found_url:
            print(f"Found for {map_name} ({q}): {found_url}")
            break
            
    if found_url:
        success = process_and_save(found_url, out_file)
        if not success:
            print(f"[WARN] Failed to save {map_name}")
    else:
        print(f"[NOT FOUND] {map_name}")

print("Done processing map previews.")
