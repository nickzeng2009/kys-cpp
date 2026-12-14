#!/usr/bin/python3
"""占位头像：取程靈素头像 head/2.png，只把黄背心改成巨蟒绿（脸、头发、斗笠不动）→ head/998.png。
用法：make_head.py <head/2.png> <输出 998.png>"""
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert("RGBA")
out = Image.new("RGBA", im.size, (0, 0, 0, 0))
op, np_ = im.load(), out.load()
for y in range(im.height):
    for x in range(im.width):
        r, g, b, a = op[x, y]
        if a:
            np_[x, y] = (24, 104, 40, a) if (r > 170 and g > 140 and b < 110 and r - b > 110) else (r, g, b, a)
out.save(sys.argv[2])
print("saved", sys.argv[2], im.size)
