"""Compare two renders of the same view, pixel by pixel.

usage: python tools/compare_images.py ours.png reference.png [--out DIR] [--scale 4] [--crop X,Y,W,H]

Prints how far apart the images are and writes into DIR (default: compare/):
  heatmap.png  the per-pixel difference, amplified by --scale (black = identical)
  strip.png    ours | reference | heatmap, side by side
  flicker.gif  the two images alternating, the quickest way to see what moved or changed colour
Needs Pillow and NumPy: pip install pillow numpy
"""
import argparse
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

# Black -> purple -> orange -> pale yellow, so small and large differences are both easy to tell apart.
HEAT_STOPS = np.array([[0, 0, 0], [80, 18, 123], [221, 81, 58], [252, 253, 191]], dtype=np.float32)


def heat(values):
    """Maps 0..255 to the colour ramp above."""
    t = np.clip(values / 255.0, 0.0, 1.0) * (len(HEAT_STOPS) - 1)
    low = np.floor(t).astype(int).clip(0, len(HEAT_STOPS) - 2)
    frac = (t - low)[..., None]
    return (HEAT_STOPS[low] * (1 - frac) + HEAT_STOPS[low + 1] * frac).astype(np.uint8)


def labelled(image, text):
    image = image.copy()
    draw = ImageDraw.Draw(image)
    draw.rectangle([0, 0, 8 + 7 * len(text), 20], fill=(0, 0, 0))
    draw.text((4, 4), text, fill=(255, 255, 255))
    return image


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("ours")
    parser.add_argument("reference")
    parser.add_argument("--out", default="compare", help="folder for the output images")
    parser.add_argument("--scale", type=float, default=4.0, help="heatmap amplification")
    parser.add_argument("--crop", help="compare only this rectangle: X,Y,W,H in pixels from the top left")
    args = parser.parse_args()

    ours = Image.open(args.ours).convert("RGB")
    ref = Image.open(args.reference).convert("RGB")
    if ours.size != ref.size:
        sys.exit(f"The images differ in size: {ours.size} and {ref.size}. Render both at the same size.")
    if args.crop:
        x, y, w, h = (int(v) for v in args.crop.split(","))
        ours, ref = ours.crop((x, y, x + w, y + h)), ref.crop((x, y, x + w, y + h))

    a = np.asarray(ours, dtype=np.int16)
    b = np.asarray(ref, dtype=np.int16)
    diff = np.abs(a - b)
    per_pixel = diff.max(axis=2)   # the worst channel of each pixel
    mse = np.mean((a - b).astype(np.float64) ** 2)
    psnr = float("inf") if mse == 0 else 10 * math.log10(255.0**2 / mse)

    print(f"Compared {ours.size[0]} x {ours.size[1]} pixels")
    print(f"  mean difference      {diff.mean():6.2f} of 255   (R {diff[..., 0].mean():.2f}, "
          f"G {diff[..., 1].mean():.2f}, B {diff[..., 2].mean():.2f})")
    print(f"  mean signed (ours - reference)  R {np.mean(a[..., 0] - b[..., 0]):+.2f}, "
          f"G {np.mean(a[..., 1] - b[..., 1]):+.2f}, B {np.mean(a[..., 2] - b[..., 2]):+.2f}")
    print(f"  largest difference   {per_pixel.max()} of 255")
    for threshold in (4, 16, 32):
        print(f"  pixels off by > {threshold:2d}   {100.0 * np.mean(per_pixel > threshold):6.2f} %")
    print(f"  PSNR                 {psnr:6.2f} dB   (higher is closer; above 40 is hard to see)")

    os.makedirs(args.out, exist_ok=True)
    heatmap = Image.fromarray(heat(per_pixel.astype(np.float32) * args.scale))
    heatmap.save(os.path.join(args.out, "heatmap.png"))

    w, h = ours.size
    strip = Image.new("RGB", (3 * w, h))
    strip.paste(labelled(ours, "ours"), (0, 0))
    strip.paste(labelled(ref, "reference"), (w, 0))
    strip.paste(labelled(heatmap, f"difference x{args.scale:g}"), (2 * w, 0))
    strip.save(os.path.join(args.out, "strip.png"))

    frames = [labelled(ours, "ours"), labelled(ref, "reference")]
    frames[0].save(os.path.join(args.out, "flicker.gif"), save_all=True, append_images=frames[1:],
                   duration=700, loop=0)
    print(f"Wrote heatmap.png, strip.png and flicker.gif to {os.path.abspath(args.out)}")


if __name__ == "__main__":
    main()