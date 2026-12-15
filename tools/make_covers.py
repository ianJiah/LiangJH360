# -*- coding: utf-8 -*-
"""
封面批量标准化与资源整理工具（阶段五 P2 运维增强）。

兼容旧版极简用法：
    python tools/make_covers.py <源图目录> <输出目录>

扩展用法：
    python tools/make_covers.py <源图目录> <输出目录> [--dds] [--dds-only]
        [--texconv <texconv路径>] [--size 256] [--gravity center|top|bottom]
        [--match-rom-dir <ROM目录>]
    python tools/make_covers.py --organize-rom-dir <原始ROM目录> <整理输出目录>
        [--covers-src <源图目录>] [--covers-dst <封面输出目录>] [--dds] [--dry-run]

功能：
    1. 读取源目录图片（jpg/png/webp/bmp），统一输出 256x256 PNG（等比缩放+居中/偏上/偏下裁剪）。
    2. 开启 --dds 时优先调用微软 texconv 生成 DXT1 .dds；若未找到 texconv，则使用内置纯 Python
       DXT1 编码器生成 Xbox 360 / Direct3D 9 兼容的 DDS 纹理。
    3. 开启 --organize-rom-dir 时自动将超长或含非 ASCII 字符的 ROM 名称规范化为 FATX 安全短名
       （单段总长 <= 42、主名 <= 32），生成 gbk_map.dat 映射建议，并自动匹配重命名对应封面。
"""
import argparse
import hashlib
import os
import re
import shutil
import struct
import subprocess
import sys

try:
    from PIL import Image
except ImportError:
    Image = None

TARGET = 256
IMAGE_EXTS = (".jpg", ".jpeg", ".png", ".webp", ".bmp")
ROM_EXTS = (
    ".nes", ".md", ".bin", ".gen", ".smd", ".gba",
    ".sfc", ".smc", ".fig", ".swc", ".zip",
    ".chd", ".m3u", ".pbp", ".cue",
)


def make_fatx_short_stem(raw_stem, used_stems):
    """将任意 ROM 主名转换为纯 ASCII 且适合 FATX 分区（<= 32 字符）的短名。"""
    ascii_only = re.sub(r"[^A-Za-z0-9]+", "_", raw_stem).strip("_").lower()
    if not ascii_only:
        digest = hashlib.md5(raw_stem.encode("utf-8", errors="replace")).hexdigest()[:8]
        ascii_only = "game_" + digest
    candidate = ascii_only[:28]
    if candidate not in used_stems:
        used_stems.add(candidate)
        return candidate
    suffix_hash = hashlib.md5(raw_stem.encode("utf-8", errors="replace")).hexdigest()[:4]
    idx = 1
    while True:
        stem = "{0}_{1}_{2}".format(candidate[:22], suffix_hash, idx)[:32]
        if stem not in used_stems:
            used_stems.add(stem)
            return stem
        idx += 1


def _rgb_to_565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def encode_dxt1_dds(img_rgb, dds_path):
    """纯 Python DXT1 (BC1) 4x4 块压缩，用于未安装 texconv 时的零依赖兜底。"""
    w, h = img_rgb.size
    if w % 4 != 0 or h % 4 != 0:
        raise ValueError("DXT1 requires dimensions divisible by 4")

    pixels = img_rgb.tobytes()
    out = bytearray()
    # 标准 DDS 文件头（128 字节）
    out += b"DDS "
    out += struct.pack("<7I", 124, 0x00081007, h, w, max(1, (w // 4) * (h // 4) * 8), 0, 1)
    out += b"\x00" * (11 * 4)
    out += struct.pack("<2I4s5I", 32, 0x4, b"DXT1", 0, 0, 0, 0, 0)
    out += struct.pack("<5I", 0x1000, 0, 0, 0, 0)

    stride = w * 3
    for by in range(0, h, 4):
        for bx in range(0, w, 4):
            block = []
            min_lum = 1e9
            max_lum = -1.0
            c0 = (0, 0, 0)
            c1 = (0, 0, 0)
            for py in range(4):
                row_off = (by + py) * stride + bx * 3
                for px in range(4):
                    off = row_off + px * 3
                    r, g, b = pixels[off], pixels[off + 1], pixels[off + 2]
                    block.append((r, g, b))
                    lum = 0.299 * r + 0.587 * g + 0.114 * b
                    if lum < min_lum:
                        min_lum = lum
                        c1 = (r, g, b)
                    if lum > max_lum:
                        max_lum = lum
                        c0 = (r, g, b)

            q0 = _rgb_to_565(*c0)
            q1 = _rgb_to_565(*c1)
            if q0 < q1:
                q0, q1 = q1, q0
                c0, c1 = c1, c0

            if q0 == q1:
                out += struct.pack("<HHI", q0, q1, 0)
                continue

            pal = [
                c0,
                c1,
                ((2 * c0[0] + c1[0]) // 3, (2 * c0[1] + c1[1]) // 3, (2 * c0[2] + c1[2]) // 3),
                ((c0[0] + 2 * c1[0]) // 3, (c0[1] + 2 * c1[1]) // 3, (c0[2] + 2 * c1[2]) // 3),
            ]
            indices = 0
            for idx, (r, g, b) in enumerate(block):
                best_i = 0
                best_d = 1 << 30
                for pi, (pr, pg, pb) in enumerate(pal):
                    d = (r - pr) * (r - pr) + (g - pg) * (g - pg) + (b - pb) * (b - pb)
                    if d < best_d:
                        best_d = d
                        best_i = pi
                indices |= (best_i << (idx * 2))
            out += struct.pack("<HHI", q0, q1, indices)

    with open(dds_path, "wb") as fp:
        fp.write(out)


def find_texconv(explicit_path=None):
    if explicit_path and os.path.isfile(explicit_path):
        return explicit_path
    return shutil.which("texconv")


def convert_to_dds(png_path, dds_path, img_rgb, texconv_exe):
    if texconv_exe:
        dst_dir = os.path.dirname(dds_path) or "."
        cmd = [texconv_exe, "-f", "DXT1", "-m", "1", "-y", "-o", dst_dir, png_path]
        res = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        if res.returncode == 0 and os.path.isfile(dds_path):
            return "texconv"
    encode_dxt1_dds(img_rgb, dds_path)
    return "builtin-dxt1"


def make_cover(src_path, dst_png_path, target_size=TARGET, gravity="center",
               emit_dds=False, dds_only=False, texconv_exe=None):
    if Image is None:
        raise RuntimeError("Pillow is not installed (run: pip install Pillow)")
    img = Image.open(src_path).convert("RGB")
    # 等比缩放铺满目标尺寸
    scale = max(float(target_size) / img.width, float(target_size) / img.height)
    new_w = int(img.width * scale + 0.5)
    new_h = int(img.height * scale + 0.5)
    img = img.resize((new_w, new_h), Image.LANCZOS)

    left = (img.width - target_size) // 2
    if gravity == "top":
        top = 0
    elif gravity == "bottom":
        top = max(0, img.height - target_size)
    else:
        top = (img.height - target_size) // 2
    img = img.crop((left, top, left + target_size, top + target_size))

    os.makedirs(os.path.dirname(dst_png_path) or ".", exist_ok=True)
    if not dds_only or (emit_dds and texconv_exe):
        img.save(dst_png_path, "PNG", optimize=True)

    dds_mode = None
    if emit_dds:
        dds_path = os.path.splitext(dst_png_path)[0] + ".dds"
        dds_mode = convert_to_dds(dst_png_path, dds_path, img, texconv_exe)
        if dds_only and os.path.isfile(dst_png_path) and os.path.isfile(dds_path):
            os.remove(dst_png_path)
    return dds_mode


def organize_rom_dir(rom_src, rom_dst, covers_src=None, covers_dst=None,
                     target_size=TARGET, gravity="center", emit_dds=False,
                     dds_only=False, texconv_exe=None, dry_run=False):
    if not os.path.isdir(rom_src):
        print("rom_src not found:", rom_src)
        return 1

    cover_lookup = {}
    if covers_src and os.path.isdir(covers_src):
        for cname in sorted(os.listdir(covers_src)):
            if cname.lower().endswith(IMAGE_EXTS):
                cover_lookup[os.path.splitext(cname)[0].lower()] = os.path.join(covers_src, cname)

    if not dry_run:
        os.makedirs(rom_dst, exist_ok=True)
        if covers_dst:
            os.makedirs(covers_dst, exist_ok=True)

    used_stems = set()
    gbk_rows = []
    moved = 0
    covers_matched = 0

    for fname in sorted(os.listdir(rom_src)):
        src_path = os.path.join(rom_src, fname)
        if not os.path.isfile(src_path):
            continue
        stem, ext = os.path.splitext(fname)
        if ext.lower() not in ROM_EXTS:
            continue

        short_stem = make_fatx_short_stem(stem, used_stems)
        dst_name = short_stem + ext.lower()
        dst_path = os.path.join(rom_dst, dst_name)
        gbk_rows.append("{0},{1}".format(short_stem, stem))
        print("ROM: {0} -> {1}".format(fname, dst_name))

        if not dry_run:
            shutil.copy2(src_path, dst_path)
        moved += 1

        cover_src_file = cover_lookup.get(stem.lower()) or cover_lookup.get(short_stem.lower())
        if cover_src_file and covers_dst:
            dst_png = os.path.join(covers_dst, short_stem + ".png")
            if not dry_run:
                make_cover(cover_src_file, dst_png, target_size, gravity,
                           emit_dds, dds_only, texconv_exe)
            print("  COVER: {0} -> {1}".format(os.path.basename(cover_src_file), short_stem))
            covers_matched += 1

    if gbk_rows and not dry_run:
        map_path = os.path.join(rom_dst, "gbk_map_generated.txt")
        with open(map_path, "w", encoding="utf-8") as fp:
            fp.write("\n".join(gbk_rows) + "\n")
        print("map written:", map_path)

    print("organize done: roms={0}, covers={1}, dry_run={2}".format(moved, covers_matched, dry_run))
    return 0


def parse_args(argv):
    parser = argparse.ArgumentParser(
        description="LiangJH360 cover standardizer & optional FATX ROM organizer"
    )
    parser.add_argument("src_dir", nargs="?", help="Source cover directory (legacy positional arg)")
    parser.add_argument("dst_dir", nargs="?", help="Destination cover directory (legacy positional arg)")
    parser.add_argument("--dds", action="store_true", help="Also generate DXT1 .dds files")
    parser.add_argument("--dds-only", action="store_true", help="Keep only .dds output when --dds is set")
    parser.add_argument("--texconv", default=None, help="Optional path to texconv.exe")
    parser.add_argument("--size", type=int, default=TARGET, help="Target square cover size (default: 256)")
    parser.add_argument("--gravity", choices=("center", "top", "bottom"), default="center",
                        help="Vertical crop anchor")
    parser.add_argument("--organize-rom-dir", nargs=2, metavar=("ROM_SRC", "ROM_DST"),
                        help="Normalize ROM filenames to FATX ASCII short names and match covers")
    parser.add_argument("--covers-src", default=None, help="Source cover folder for --organize-rom-dir")
    parser.add_argument("--covers-dst", default=None, help="Output cover folder for --organize-rom-dir")
    parser.add_argument("--dry-run", action="store_true", help="Preview --organize-rom-dir without writing files")
    return parser.parse_args(argv)


def main():
    args = parse_args(sys.argv[1:])
    texconv_exe = find_texconv(args.texconv) if args.dds else None

    if args.organize_rom_dir:
        return organize_rom_dir(
            args.organize_rom_dir[0],
            args.organize_rom_dir[1],
            covers_src=args.covers_src or args.src_dir,
            covers_dst=args.covers_dst or args.dst_dir,
            target_size=args.size,
            gravity=args.gravity,
            emit_dds=args.dds or args.dds_only,
            dds_only=args.dds_only,
            texconv_exe=texconv_exe,
            dry_run=args.dry_run,
        )

    if not args.src_dir or not args.dst_dir:
        print("usage: python tools/make_covers.py <src_dir> <dst_dir> [--dds] [--size 256]")
        return 1

    src_dir, dst_dir = args.src_dir, args.dst_dir
    if not os.path.isdir(src_dir):
        print("src_dir not found:", src_dir)
        return 1
    os.makedirs(dst_dir, exist_ok=True)

    count = 0
    for name in sorted(os.listdir(src_dir)):
        if not name.lower().endswith(IMAGE_EXTS):
            continue
        stem = os.path.splitext(name)[0]
        dst = os.path.join(dst_dir, stem + ".png")
        try:
            mode = make_cover(
                os.path.join(src_dir, name), dst,
                target_size=args.size,
                gravity=args.gravity,
                emit_dds=args.dds or args.dds_only,
                dds_only=args.dds_only,
                texconv_exe=texconv_exe,
            )
            tag = " ({0})".format(mode) if mode else ""
            print("OK:" + tag, dst if not args.dds_only else os.path.splitext(dst)[0] + ".dds")
            count += 1
        except Exception as exc:  # noqa: BLE001
            print("FAIL:", name, exc)

    print("done:", count, "covers ->", dst_dir)
    return 0


if __name__ == "__main__":
    sys.exit(main())