#!/usr/bin/env python3
"""Extract isolated WinGDPS sprites from the supplied Geometry Dash HD atlas.

Demon sprites are selected as individual connected alpha components, with
separate pink brain components merged only where the source atlas stores them
detached. Requires Pillow, NumPy and OpenCV.
"""
from pathlib import Path
from PIL import Image
import numpy as np
import cv2
import json

ROOT = Path(__file__).resolve().parents[1]
ATLAS = ROOT / "reference" / "original_textures" / "GJ_GameSheet03-hd.png"
OUT = ROOT / "resources" / "icons"

# Main Demon-head component bounds (x, y, width, height), individually
# observed in the source atlas. These are not uniform grid cells.
DEMON_COMPONENTS = [
    (2,2067,98,90), (114,2050,96,95), (224,2051,98,90),
    (328,2067,86,71), (427,2068,81,67), (527,2067,63,66),
    (603,2050,70,81), (678,2050,74,81), (758,2050,67,79),
    (839,2050,69,79), (932,2051,96,78), (1055,2050,60,77),
    (1135,2051,102,74), (1248,2051,86,71), (1347,2052,81,67),
    (1447,2051,63,66), (1523,2051,70,64), (1598,2051,74,64),
    (1678,2052,67,61), (1759,2052,69,61), (1853,2051,60,60),
]
# Detached pink-brain sprites, paired with Demon icons 1, 4, 5 and 6.
DETACHED_BRAINS = {
    1: (38,2050,26,21), 4: (358,2050,26,21),
    5: (455,2050,26,21), 6: (546,2050,26,21),
}

FACE_BOXES = [
    (1954,2051,2014,2111), (28,2209,88,2269), (116,2208,179,2288),
    (182,2208,242,2287), (256,2208,317,2287), (346,2208,406,2285),
    (422,2208,482,2286), (489,2208,549,2285), (566,2208,627,2286),
    (648,2208,709,2287), (738,2208,798,2285), (818,2210,899,2277),
    (903,2209,973,2273), (976,2209,1050,2273), (1052,2210,1112,2271),
    (1116,2210,1183,2271), (1189,2210,1258,2271), (1262,2210,1322,2271),
    (1336,2210,1397,2271), (1412,2209,1472,2270), (1484,2209,1545,2270),
]
BOTTOM_BOXES = [(1861,2209,1921,2269), (1946,2209,2006,2269)]

def find_component(labels, stats, rect):
    x,y,w,h = rect
    for idx in range(1, len(stats)):
        sx,sy,sw,sh,area = stats[idx]
        if (int(sx),int(sy),int(sw),int(sh)) == (x,y,w,h):
            return idx
    raise RuntimeError(f"Alpha component not found at {rect}")

def extract_demons(atlas):
    rgba = np.asarray(atlas.convert("RGBA"))
    alpha = rgba[:,:,3]
    count, labels, stats, _ = cv2.connectedComponentsWithStats((alpha > 0).astype(np.uint8), 8)
    brain_ids = {i: find_component(labels, stats, b) for i,b in DETACHED_BRAINS.items()}
    result = []
    for i, rect in enumerate(DEMON_COMPONENTS, start=1):
        comp_id = find_component(labels, stats, rect)
        mask = labels == comp_id
        brain_box = None
        if i in brain_ids:
            mask |= labels == brain_ids[i]
            brain_box = DETACHED_BRAINS[i]
        ys,xs = np.where(mask)
        x0,x1 = int(xs.min()), int(xs.max()+1)
        y0,y1 = int(ys.min()), int(ys.max()+1)
        pad = 2
        bx0,by0 = max(0,x0-pad),max(0,y0-pad)
        bx1,by1 = min(atlas.width,x1+pad),min(atlas.height,y1+pad)
        crop = rgba[by0:by1,bx0:bx1].copy()
        local = mask[by0:by1,bx0:bx1]
        crop[~local,3] = 0
        crop[~local,:3] = 0
        name = f"atlas_demon_{i:02d}.png"
        Image.fromarray(crop, "RGBA").save(OUT/name, optimize=True)
        result.append({
            "file":name, "component_box":[rect[0],rect[1],rect[0]+rect[2],rect[1]+rect[3]],
            "merged_brain_box":([brain_box[0],brain_box[1],brain_box[0]+brain_box[2],brain_box[1]+brain_box[3]] if brain_box else None),
            "crop_box":[bx0,by0,bx1,by1], "size":[bx1-bx0,by1-by0],
            "alpha_bbox":[x0-bx0,y0-by0,x1-bx0,y1-by0]
        })
    return result

def crop_box(atlas, box):
    # Individual tight crop boxes for the face/special sprites.
    x1,y1,x2,y2 = box
    return atlas.crop((max(0,x1-1),max(0,y1-1),min(atlas.width,x2+1),min(atlas.height,y2+1)))

def main():
    OUT.mkdir(parents=True,exist_ok=True)
    atlas = Image.open(ATLAS).convert("RGBA")
    manifest = {"source":"GJ_GameSheet03-hd.png", "note":"Demon sprites extracted by per-icon alpha components. Face and bottom sprites use individual tight crop boxes.", "demon":[], "face":[], "bottom":[]}
    manifest["demon"] = extract_demons(atlas)
    for i,box in enumerate(FACE_BOXES,1):
        name=f"atlas_face_{i:02d}.png"; crop=crop_box(atlas,box); crop.save(OUT/name,optimize=True)
        manifest["face"].append({"file":name,"atlas_box":box,"size":list(crop.size)})
    for i,box in enumerate(BOTTOM_BOXES,1):
        name=f"atlas_bottom_{i:02d}.png"; crop=crop_box(atlas,box); crop.save(OUT/name,optimize=True)
        manifest["bottom"].append({"file":name,"atlas_box":box,"size":list(crop.size)})
    (OUT/"crop_manifest.json").write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding="utf-8")
    print(f"Wrote {len(manifest['demon'])} Demon, {len(manifest['face'])} face/special and {len(manifest['bottom'])} extra icons.")

if __name__ == "__main__":
    main()
