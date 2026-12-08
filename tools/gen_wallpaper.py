#!/usr/bin/env python3
import os
import sys

OUT_PATH = os.path.join("kernel", "wallpaper_data.h")
SRC_PATH = os.path.join("media", "wallpaper.jpg")
W, H = 640, 360  # компактный буфер 16:9, растягивается на весь экран при отрисовке

def generate_from_image(path):
    try:
        from PIL import Image
        img = Image.open(path).convert("RGB").resize((W, H), Image.Resampling.BILINEAR)
        pixels = []
        for y in range(H):
            for x in range(W):
                r, g, b = img.getpixel((x, y))
                pixels.append((r << 16) | (g << 8) | b)
        return pixels
    except Exception as e:
        print(f"gen_wallpaper: PIL fallback ({e})", file=sys.stderr)
        return None

def generate_fallback():
    pixels = []
    for y in range(H):
        for x in range(W):
            r = int(20 + (x / W) * 40)
            g = int(80 + (x / W) * 110)
            b = int(170 + (1.0 - y / H) * 75)
            pixels.append((r << 16) | (g << 8) | b)
    return pixels


def generate_custom():
    src = os.path.join("media", "custom-wallpaper.webp")
    out = os.path.join("kernel", "wallpaper_custom_data.h")
    if not os.path.exists(src):
        return
    from PIL import Image
    image = Image.open(src).convert("RGB")
    scale = max(W / image.width, H / image.height)
    nw, nh = round(image.width * scale), round(image.height * scale)
    image = image.resize((nw, nh), Image.Resampling.LANCZOS)
    left, top = (nw - W) // 2, (nh - H) // 2
    image = image.crop((left, top, left + W, top + H))
    pixels = [(r << 16) | (g << 8) | b for r, g, b in image.getdata()]
    with open(out, "w", encoding="utf-8") as f:
        f.write("/* Auto-generated from media/custom-wallpaper.webp */\n")
        f.write("#ifndef NEXTOS_WALLPAPER_CUSTOM_DATA_H\n#define NEXTOS_WALLPAPER_CUSTOM_DATA_H\n")
        f.write("#include <stdint.h>\n")
        f.write(f"#define CUSTOM_WALLPAPER_W {W}\n#define CUSTOM_WALLPAPER_H {H}\n")
        f.write("static const uint32_t custom_wallpaper_pixels[CUSTOM_WALLPAPER_W * CUSTOM_WALLPAPER_H] = {\n")
        for i in range(0, len(pixels), 12):
            chunk = ", ".join(f"0x{p:06X}u" for p in pixels[i:i+12])
            f.write(f"    {chunk},\n")
        f.write("};\n#endif\n")

def main():
    pixels = generate_from_image(SRC_PATH) if os.path.exists(SRC_PATH) else None
    if pixels is None:
        pixels = generate_fallback()
    generate_custom()

    os.makedirs(os.path.dirname(OUT_PATH), exist_ok=True)
    with open(OUT_PATH, "w", encoding="utf-8") as f:
        f.write("/* Auto-generated from media/wallpaper.jpg */\n")
        f.write("#ifndef NEXTOS_WALLPAPER_DATA_H\n")
        f.write("#define NEXTOS_WALLPAPER_DATA_H\n\n")
        f.write("#include <stdint.h>\n\n")
        f.write(f"#define WALLPAPER_W {W}\n")
        f.write(f"#define WALLPAPER_H {H}\n\n")
        f.write("static const uint32_t wallpaper_pixels[WALLPAPER_W * WALLPAPER_H] = {\n")
        for i in range(0, len(pixels), 12):
            chunk = ", ".join(f"0x{p:06X}u" for p in pixels[i:i+12])
            f.write(f"    {chunk},\n")
        f.write("};\n\n#endif\n")

if __name__ == "__main__":
    main()
