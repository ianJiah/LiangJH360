# -*- coding: utf-8 -*-
"""
封面批量标准化工具（方向 A 收尾，P3b 骨架）。

用法：
    python tools/make_covers.py <源图目录> <输出目录>

功能：
    读取源目录图片（jpg/png/webp/bmp），统一输出 256x256 PNG。
    裁剪策略：等比缩放铺满 256x256 后居中裁剪（保主体，牺牲边缘）。
    输出命名 = 源文件主名 + .png（与 games_index.dat 的 short_name 对齐）。

依赖：
    pip install Pillow

后续可扩展：
    - DXT1 DDS 输出（接微软 texconv 或纯 Python DXT1 编码器）
    - 竖版封面标题偏移裁剪（保标题偏上/偏下）
"""
import os
import sys

from PIL import Image

TARGET = 256


def make_cover(src_path, dst_path):
    img = Image.open(src_path).convert("RGB")
    # 等比缩放铺满目标尺寸
    scale = max(TARGET / img.width, TARGET / img.height)
    new_w = int(img.width * scale + 0.5)
    new_h = int(img.height * scale + 0.5)
    img = img.resize((new_w, new_h), Image.LANCZOS)
    # 居中裁剪到 256x256
    left = (img.width - TARGET) // 2
    top = (img.height - TARGET) // 2
    img = img.crop((left, top, left + TARGET, top + TARGET))
    img.save(dst_path, "PNG", optimize=True)


def main():
    if len(sys.argv) != 3:
        print("usage: python tools/make_covers.py <src_dir> <dst_dir>")
        return 1
    src_dir, dst_dir = sys.argv[1], sys.argv[2]
    if not os.path.isdir(src_dir):
        print("src_dir not found:", src_dir)
        return 1
    os.makedirs(dst_dir, exist_ok=True)

    exts = (".jpg", ".jpeg", ".png", ".webp", ".bmp")
    count = 0
    for name in sorted(os.listdir(src_dir)):
        if not name.lower().endswith(exts):
            continue
        stem = os.path.splitext(name)[0]
        dst = os.path.join(dst_dir, stem + ".png")
        try:
            make_cover(os.path.join(src_dir, name), dst)
            print("OK:", dst)
            count += 1
        except Exception as exc:  # noqa: BLE001
            print("FAIL:", name, exc)

    print("done:", count, "covers ->", dst_dir)
    return 0


if __name__ == "__main__":
    sys.exit(main())