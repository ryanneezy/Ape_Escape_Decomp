#!/usr/bin/env python3
"""render_diff.py: per-pixel render diff between native and Redux frames (T23).

Compares display-area PNGs and optional raw VRAM dumps, with configurable
tolerance for dithering and rounding differences.

Usage:
    render_diff.py <native_dir> <redux_dir> [--tolerance N] [--out diff_dir] [--json report.json]
    render_diff.py --self-test
"""

import argparse
import json
import os
import struct
import sys
import tempfile

try:
    from PIL import Image
    import numpy as np
    HAS_PIL = True
except ImportError:
    HAS_PIL = False


def compare_png(native_path, redux_path, tolerance=1):
    """Compare two PNG images pixel-by-pixel.

    Returns (max_error, mean_error, diff_pixels, total_pixels, diff_image).
    diff_image is a numpy array (H, W, 3) highlighting differences, or None.
    """
    if not HAS_PIL:
        return None

    img_n = Image.open(native_path).convert("RGB")
    img_r = Image.open(redux_path).convert("RGB")

    if img_n.size != img_r.size:
        return {
            "match": False,
            "error": f"size mismatch: {img_n.size} vs {img_r.size}",
            "max_error": 255,
            "mean_error": 0,
            "diff_pixels": max(img_n.size[0] * img_n.size[1],
                               img_r.size[0] * img_r.size[1]),
            "total_pixels": max(img_n.size[0] * img_n.size[1],
                                img_r.size[0] * img_r.size[1]),
            "diff_image": None,
        }

    arr_n = np.array(img_n, dtype=np.int16)
    arr_r = np.array(img_r, dtype=np.int16)

    diff = np.abs(arr_n - arr_r)
    per_pixel_max = diff.max(axis=2)  # max channel diff per pixel

    max_error = int(per_pixel_max.max())
    mean_error = float(per_pixel_max.mean())
    diff_pixels = int((per_pixel_max > tolerance).sum())
    total_pixels = per_pixel_max.shape[0] * per_pixel_max.shape[1]

    # Build a diff visualization: red where difference exceeds tolerance.
    diff_img = np.zeros((*per_pixel_max.shape, 3), dtype=np.uint8)
    mask = per_pixel_max > tolerance
    # Scale the error to 0-255 for visibility.
    scaled = np.clip(per_pixel_max * 4, 0, 255).astype(np.uint8)
    diff_img[mask, 0] = scaled[mask]  # red channel = error magnitude
    diff_img[~mask, 1] = 32  # faint green for matching pixels

    return {
        "match": diff_pixels == 0,
        "max_error": max_error,
        "mean_error": round(mean_error, 3),
        "diff_pixels": diff_pixels,
        "total_pixels": total_pixels,
        "diff_image": diff_img,
    }


def compare_vram_raw(native_path, redux_path, tolerance=1):
    """Compare raw 16-bit VRAM dumps (1024x512 x u16, little-endian).

    Each pixel is RGB555 (or ABGR1555): bits [4:0]=R, [9:5]=G, [14:10]=B, [15]=A.
    """
    with open(native_path, "rb") as f:
        data_n = f.read()
    with open(redux_path, "rb") as f:
        data_r = f.read()

    if len(data_n) != len(data_r):
        return {
            "match": False,
            "error": f"size mismatch: {len(data_n)} vs {len(data_r)}",
            "max_error": 31,
            "diff_pixels": max(len(data_n), len(data_r)) // 2,
            "total_pixels": max(len(data_n), len(data_r)) // 2,
        }

    n_pixels = len(data_n) // 2
    fmt = f"<{n_pixels}H"
    pixels_n = struct.unpack(fmt, data_n)
    pixels_r = struct.unpack(fmt, data_r)

    max_error = 0
    diff_pixels = 0
    for pn, pr in zip(pixels_n, pixels_r):
        rn, gn, bn = pn & 0x1F, (pn >> 5) & 0x1F, (pn >> 10) & 0x1F
        rr, gr, br = pr & 0x1F, (pr >> 5) & 0x1F, (pr >> 10) & 0x1F
        err = max(abs(rn - rr), abs(gn - gr), abs(bn - br))
        if err > max_error:
            max_error = err
        if err > tolerance:
            diff_pixels += 1

    return {
        "match": diff_pixels == 0,
        "max_error": max_error,
        "diff_pixels": diff_pixels,
        "total_pixels": n_pixels,
    }


def run_comparison(native_dir, redux_dir, tolerance=1, out_dir=None, json_path=None):
    """Compare all matching frame files between two directories."""
    results = []

    native_files = sorted(os.listdir(native_dir))
    redux_files = set(os.listdir(redux_dir))

    for fname in native_files:
        if fname not in redux_files:
            continue

        native_path = os.path.join(native_dir, fname)
        redux_path = os.path.join(redux_dir, fname)

        if fname.endswith(".png"):
            r = compare_png(native_path, redux_path, tolerance)
            if r is None:
                print(f"  {fname}: skipped (PIL not available)")
                continue
            diff_img = r.pop("diff_image", None)
            r["file"] = fname
            r["type"] = "png"

            if out_dir and diff_img is not None and not r["match"]:
                os.makedirs(out_dir, exist_ok=True)
                diff_path = os.path.join(out_dir, f"diff_{fname}")
                Image.fromarray(diff_img).save(diff_path)
                r["diff_path"] = diff_path

            status = "MATCH" if r["match"] else f"DIFF ({r['diff_pixels']} px, max={r['max_error']})"
            print(f"  {fname}: {status}")
            results.append(r)

        elif fname.endswith(".raw") or fname.endswith(".vram"):
            r = compare_vram_raw(native_path, redux_path, tolerance)
            r["file"] = fname
            r["type"] = "vram"

            status = "MATCH" if r["match"] else f"DIFF ({r['diff_pixels']} px, max={r['max_error']})"
            print(f"  {fname}: {status}")
            results.append(r)

    if json_path:
        summary = {
            "tolerance": tolerance,
            "total_files": len(results),
            "matching": sum(1 for r in results if r["match"]),
            "differing": sum(1 for r in results if not r["match"]),
            "files": results,
        }
        with open(json_path, "w") as f:
            json.dump(summary, f, indent=2)
        print(f"\nReport written to {json_path}")

    all_match = all(r["match"] for r in results)
    if results:
        print(f"\n{'ALL MATCH' if all_match else 'DIFFERENCES FOUND'} "
              f"({sum(1 for r in results if r['match'])}/{len(results)} files match)")
    else:
        print("No matching files found to compare.")

    return 0 if all_match else 1


def self_test():
    """Create synthetic test images and verify the diff tool works."""
    print("render_diff.py self-test:")

    if not HAS_PIL:
        print("  PIL/numpy not available — testing VRAM-only path")
    else:
        # Test 1: identical PNGs.
        with tempfile.TemporaryDirectory() as td:
            img = Image.new("RGB", (16, 16), (128, 64, 32))
            path_a = os.path.join(td, "frame_100.png")
            path_b = os.path.join(td, "frame_100_b.png")
            img.save(path_a)
            img.save(path_b)
            r = compare_png(path_a, path_b, tolerance=0)
            assert r["match"], "identical PNGs should match"
            assert r["max_error"] == 0
            print("  test 1 (identical PNG): PASS")

        # Test 2: PNGs with small diff within tolerance.
        with tempfile.TemporaryDirectory() as td:
            img_a = Image.new("RGB", (4, 4), (100, 100, 100))
            img_b = Image.new("RGB", (4, 4), (101, 100, 100))
            path_a = os.path.join(td, "a.png")
            path_b = os.path.join(td, "b.png")
            img_a.save(path_a)
            img_b.save(path_b)
            r = compare_png(path_a, path_b, tolerance=1)
            assert r["match"], "1-level diff with tolerance=1 should match"
            r2 = compare_png(path_a, path_b, tolerance=0)
            assert not r2["match"], "1-level diff with tolerance=0 should not match"
            assert r2["max_error"] == 1
            print("  test 2 (tolerance threshold): PASS")

        # Test 3: PNGs with large diff.
        with tempfile.TemporaryDirectory() as td:
            img_a = Image.new("RGB", (4, 4), (0, 0, 0))
            img_b = Image.new("RGB", (4, 4), (255, 0, 0))
            path_a = os.path.join(td, "a.png")
            path_b = os.path.join(td, "b.png")
            img_a.save(path_a)
            img_b.save(path_b)
            r = compare_png(path_a, path_b, tolerance=1)
            assert not r["match"]
            assert r["max_error"] == 255
            assert r["diff_pixels"] == 16
            print("  test 3 (large diff): PASS")

    # Test 4: identical VRAM dumps.
    with tempfile.TemporaryDirectory() as td:
        data = struct.pack("<8H", 0x7FFF, 0x001F, 0x03E0, 0x7C00, 0, 0, 0, 0)
        path_a = os.path.join(td, "vram_100.raw")
        path_b = os.path.join(td, "vram_100_b.raw")
        with open(path_a, "wb") as f:
            f.write(data)
        with open(path_b, "wb") as f:
            f.write(data)
        r = compare_vram_raw(path_a, path_b, tolerance=0)
        assert r["match"]
        assert r["max_error"] == 0
        print("  test 4 (identical VRAM): PASS")

    # Test 5: VRAM with small diff.
    with tempfile.TemporaryDirectory() as td:
        data_a = struct.pack("<4H", 0x001F, 0x03E0, 0x7C00, 0x7FFF)
        data_b = struct.pack("<4H", 0x001E, 0x03E0, 0x7C00, 0x7FFF)  # R differs by 1
        path_a = os.path.join(td, "a.raw")
        path_b = os.path.join(td, "b.raw")
        with open(path_a, "wb") as f:
            f.write(data_a)
        with open(path_b, "wb") as f:
            f.write(data_b)
        r = compare_vram_raw(path_a, path_b, tolerance=1)
        assert r["match"], "1-level VRAM diff with tolerance=1 should match"
        r2 = compare_vram_raw(path_a, path_b, tolerance=0)
        assert not r2["match"]
        assert r2["max_error"] == 1
        print("  test 5 (VRAM tolerance): PASS")

    print("\nAll self-tests passed.")
    return 0


def main():
    parser = argparse.ArgumentParser(description="Render diff: compare native vs Redux frames")
    parser.add_argument("native_dir", nargs="?", help="Directory of native frames")
    parser.add_argument("redux_dir", nargs="?", help="Directory of Redux reference frames")
    parser.add_argument("--tolerance", "-t", type=int, default=1,
                        help="Max per-channel error to treat as matching (default: 1)")
    parser.add_argument("--out", "-o", help="Output directory for diff images")
    parser.add_argument("--json", "-j", help="Output JSON report path")
    parser.add_argument("--self-test", action="store_true", help="Run built-in self-test")
    args = parser.parse_args()

    if args.self_test:
        return self_test()

    if not args.native_dir or not args.redux_dir:
        parser.error("native_dir and redux_dir are required (or use --self-test)")

    return run_comparison(args.native_dir, args.redux_dir, args.tolerance, args.out, args.json)


if __name__ == "__main__":
    sys.exit(main())
