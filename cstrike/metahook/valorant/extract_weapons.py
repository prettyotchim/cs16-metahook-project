import os, struct
from PIL import Image

spr_cache = {}

def load_spr(spr_path):
    if spr_path in spr_cache:
        return spr_cache[spr_path]
    with open(spr_path, 'rb') as f:
        data = f.read()
    ident, ver, typ, texfmt, rad, maxw, maxh, numf, beam, sync = struct.unpack('<4siiifiiifi', data[:40])
    pal_size = struct.unpack('<H', data[40:42])[0]
    pal_data = data[42:42 + pal_size * 3]
    offset = 42 + pal_size * 3
    grp = struct.unpack('<i', data[offset:offset+4])[0]
    originX, originY, w, h = struct.unpack('<iiii', data[offset+4:offset+20])
    pixel_data = data[offset+20:offset+20+w*h]
    
    img = Image.new('RGBA', (w, h))
    pixels = []
    for b in pixel_data:
        r = pal_data[b*3]
        g = pal_data[b*3+1]
        b_col = pal_data[b*3+2]
        lum = int(0.299*r + 0.587*g + 0.114*b_col)
        if lum > 15:
            pixels.append((255, 255, 255, lum))
        else:
            pixels.append((0, 0, 0, 0))
    img.putdata(pixels)
    spr_cache[spr_path] = img
    return img

base_dir = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
hud_path = os.path.join(base_dir, 'sprites', 'hud.txt')
out_dir = os.path.join(base_dir, 'metahook', 'valorant', 'weapons')
os.makedirs(out_dir, exist_ok=True)

count = 0
with open(hud_path, 'r', encoding='utf-8', errors='ignore') as f:
    for line in f:
        line = line.strip()
        if not line or line.startswith('//'): continue
        parts = line.split()
        if len(parts) >= 7 and parts[0].startswith('d_') and parts[1] == '640':
            name = parts[0]
            spr_file = os.path.join(base_dir, 'sprites', parts[2] + '.spr')
            if os.path.exists(spr_file):
                x, y, w, h = int(parts[3]), int(parts[4]), int(parts[5]), int(parts[6])
                spr_img = load_spr(spr_file)
                cropped = spr_img.crop((x, y, x + w, y + h))
                out_path = os.path.join(out_dir, f'{name}.png')
                cropped.save(out_path)
                count += 1

print(f'Successfully extracted {count} weapon sprites into {out_dir}')
