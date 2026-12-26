#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""生成托盘伪装用的通用图标（原创几何图形，非任何系统图标复刻）。

输出 assets/icons/*.ico，每个 ico 内含 16/24/32/48/64/128/256 七个尺寸。
用法：python3 tools/make_icons.py
"""
import os
from PIL import Image, ImageDraw

BASE = 1024
SIZES = [(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)]
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'assets', 'icons')

INK = (70, 78, 88, 255)
LINE = (150, 158, 168, 255)
BLUE = (46, 140, 240, 255)
GREEN = (70, 190, 120, 255)
PAPER = (252, 252, 252, 255)


def canvas():
    return Image.new('RGBA', (BASE, BASE), (0, 0, 0, 0))


def icon_document():
    img = canvas(); d = ImageDraw.Draw(img)
    d.rounded_rectangle([210, 120, 820, 904], radius=48, fill=PAPER, outline=INK, width=14)
    d.polygon([(640, 120), (820, 120), (820, 306)], fill=(226, 231, 236, 255))
    d.line([(640, 120), (640, 306), (820, 306)], fill=INK, width=14)
    for i, y in enumerate((430, 515, 600, 685)):
        end = 730 if i < 3 else 540
        d.line([(290, y), (end, y)], fill=LINE, width=22)
    return img


def icon_terminal():
    img = canvas(); d = ImageDraw.Draw(img)
    d.rounded_rectangle([96, 96, 928, 928], radius=90, fill=(32, 34, 38, 255))
    d.line([(210, 350), (350, 480), (210, 610)], fill=GREEN, width=48, joint='curve')
    d.line([(420, 610), (650, 610)], fill=GREEN, width=48)
    return img


def icon_settings():
    img = canvas(); d = ImageDraw.Draw(img)
    d.rounded_rectangle([96, 96, 928, 928], radius=90, fill=(242, 244, 247, 255), outline=INK, width=14)
    for y, knob in ((280, 640), (512, 400), (744, 700)):
        d.line([(200, y), (824, y)], fill=(176, 184, 194, 255), width=38)
        d.ellipse([knob - 60, y - 60, knob + 60, y + 60], fill=BLUE)
    return img


def icon_shield():
    img = canvas(); d = ImageDraw.Draw(img)
    d.polygon([(512, 110), (824, 236), (824, 560), (512, 904), (200, 560), (200, 236)],
              fill=BLUE, outline=INK)
    d.line([(352, 512), (468, 634), (684, 390)], fill=(255, 255, 255, 255), width=64, joint='curve')
    return img


def icon_info():
    img = canvas(); d = ImageDraw.Draw(img)
    d.ellipse([96, 96, 928, 928], fill=BLUE)
    d.ellipse([466, 288, 558, 380], fill=(255, 255, 255, 255))
    d.rounded_rectangle([466, 440, 558, 760], radius=20, fill=(255, 255, 255, 255))
    return img


def icon_folder():
    img = canvas(); d = ImageDraw.Draw(img)
    # 后层：带标签的文件夹背板
    d.rounded_rectangle([96, 300, 928, 872], radius=56, fill=(238, 172, 42, 255))
    d.polygon([(96, 300), (398, 300), (474, 396), (96, 396)], fill=(238, 172, 42, 255))
    # 前层：主面板
    d.rounded_rectangle([96, 402, 928, 872], radius=56, fill=(250, 198, 78, 255),
                        outline=(150, 112, 24, 255), width=12)
    return img


def main():
    os.makedirs(OUT, exist_ok=True)
    icons = {
        'document': icon_document,
        'terminal': icon_terminal,
        'settings': icon_settings,
        'shield': icon_shield,
        'info': icon_info,
        'folder': icon_folder,
    }
    for name, fn in icons.items():
        img = fn()
        path = os.path.join(OUT, name + '.ico')
        img.save(path, format='ICO', sizes=SIZES)
        print('wrote', path, os.path.getsize(path), 'bytes')


if __name__ == '__main__':
    main()
