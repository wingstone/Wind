#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""generate_bamboo_textures.py —— 程序化生成竹子的外竹壁（竹青）与竹截面（断面）贴图。

只用标准库（PNG 由 zlib 手写），不依赖 Pillow / numpy。

生成内容
--------
每个面三张图，命名与 UE 的贴图槽约定一致：

* ``T_BambooOuter_{D,N,ORM}``：外竹壁。与 ``FBambooGeometry::BuildSection`` 写出的 UV
  对齐——U 方向绕竹筒一圈（默认半径 5 cm，周长 31.4 cm），V 方向**一个单位正好是一个节间**
  （UV 的 V = 高度 / 节间高度），所以节环固定落在 V = 0 / 1 的接缝上，图案在 U、V 两个方向
  都能无缝平铺，且每一节都能和几何上的节环隆起对齐。
* ``T_BambooCut_{D,N,ORM}``：竹截面。截面 UV 是 ``0.5 + 0.5 * (x, y) / R`` 的平面投影，
  所以贴图是一张以 (0.5, 0.5) 为圆心、半径 0.5 为外壁的圆盘：管壁断面环与节内隔膜
  共用这张图，圆盘外圈是竹青侧壁，中间细密的维管束点向中心（隔膜）逐渐变淡。

用法
----
    python generate_bamboo_textures.py
    python generate_bamboo_textures.py --output Wind/Textures/Bamboo
    python generate_bamboo_textures.py --seed 7 --bump 1.5 --only outer

输出目录默认是工程根下的 ``Wind/Textures/Bamboo``（在 ``Content`` 之外，是给美术流程用的源图，
不会被 UE 当内容扫描到；要让游戏里用上，把它们导入到项目内容目录即可）。

导入设置
--------
* ``_D``   ：sRGB 打开，压缩 = 默认。
* ``_N``   ：压缩设置 = Normalmap。
* ``_ORM`` ：sRGB 关掉，R = AO、G = Roughness、B = Metallic。
"""

from __future__ import annotations

import argparse
import itertools
import math
import random
import struct
import sys
import zlib
from array import array
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
DEFAULT_OUTPUT = PROJECT_ROOT / "Wind" / "Textures" / "Bamboo"

# 与 FBambooStalkParams 的默认值一致：半径 5 cm、壁厚 0.6 cm、高 500 cm、8 个节
DEFAULT_RADIUS_CM = 5.0
DEFAULT_WALL_CM = 0.6
DEFAULT_HEIGHT_CM = 500.0
DEFAULT_NODE_COUNT = 8

TAU = math.pi * 2.0


# ---------------------------------------------------------------------------
# PNG 输出
# ---------------------------------------------------------------------------
def write_png(path: Path, width: int, height: int, pixels: bytes) -> None:
    """写 8 位 RGB（color type 2）PNG。pixels 是逐行排列的 RGB 字节。"""

    def chunk(tag: bytes, data: bytes) -> bytes:
        return (struct.pack(">I", len(data)) + tag + data
                + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF))

    stride = width * 3
    raw = bytearray()
    for row in range(height):
        raw.append(0)  # filter type: None
        raw += pixels[row * stride:(row + 1) * stride]

    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", header)
        + chunk(b"IDAT", zlib.compress(bytes(raw), 6))
        + chunk(b"IEND", b"")
    )


# ---------------------------------------------------------------------------
# 噪声与颜色工具
# ---------------------------------------------------------------------------
class TilingNoise:
    """在 U/V 两个方向都可无缝平铺的数值噪声（晶格 + smoothstep 插值）。"""

    __slots__ = ("cells_u", "cells_v", "values")

    def __init__(self, seed: int, cells_u: int, cells_v: int) -> None:
        cells_u = max(1, cells_u)
        cells_v = max(1, cells_v)
        rng = random.Random(seed)
        self.cells_u = cells_u
        self.cells_v = cells_v
        self.values = array("f", (rng.random() for _ in range(cells_u * cells_v)))

    def sample(self, u: float, v: float) -> float:
        cells_u = self.cells_u
        cells_v = self.cells_v
        values = self.values

        x = u * cells_u
        y = v * cells_v
        xi = int(x)
        yi = int(y)
        fx = x - xi
        fy = y - yi
        x0 = xi % cells_u
        y0 = yi % cells_v
        x1 = x0 + 1 if x0 + 1 < cells_u else 0
        y1 = y0 + 1 if y0 + 1 < cells_v else 0

        sx = fx * fx * (3.0 - 2.0 * fx)
        sy = fy * fy * (3.0 - 2.0 * fy)

        row0 = y0 * cells_u
        row1 = y1 * cells_u
        top = values[row0 + x0] + (values[row0 + x1] - values[row0 + x0]) * sx
        bottom = values[row1 + x0] + (values[row1 + x1] - values[row1 + x0]) * sx
        return top + (bottom - top) * sy


def clamp01(value: float) -> float:
    return 0.0 if value < 0.0 else (1.0 if value > 1.0 else value)


def smoothstep(edge0: float, edge1: float, value: float) -> float:
    if edge0 == edge1:
        return 0.0 if value < edge0 else 1.0
    t = clamp01((value - edge0) / (edge1 - edge0))
    return t * t * (3.0 - 2.0 * t)


def mix(a: float, b: float, t: float) -> float:
    return a + (b - a) * t


def to_byte(value: float) -> int:
    return 0 if value <= 0.0 else (255 if value >= 1.0 else int(value * 255.0 + 0.5))


def encode_normal(height: array, width: int, height_px: int, cell_cm: float, bump: float,
                  wrap: bool) -> bytes:
    """把以厘米为单位的高度场转成切线空间法线图（x 沿 U、y 沿 V、z 朝外）。"""
    out = bytearray(width * height_px * 3)
    index = 0
    for y in range(height_px):
        if wrap:
            down_index = (y - 1) % height_px
            up_index = (y + 1) % height_px
            step_v = ((up_index - down_index) % height_px) * cell_cm
        else:
            down_index = max(y - 1, 0)
            up_index = min(y + 1, height_px - 1)
            step_v = (up_index - down_index) * cell_cm
        row_down = down_index * width
        row_up = up_index * width
        row = y * width

        for x in range(width):
            if wrap:
                left_index = (x - 1) % width
                right_index = (x + 1) % width
                step_u = ((right_index - left_index) % width) * cell_cm
            else:
                left_index = max(x - 1, 0)
                right_index = min(x + 1, width - 1)
                step_u = (right_index - left_index) * cell_cm

            if step_u <= 0.0:
                step_u = cell_cm
            if step_v <= 0.0:
                step_v = cell_cm

            slope_u = (height[row + right_index] - height[row + left_index]) / step_u
            slope_v = (height[row_up + x] - height[row_down + x]) / step_v

            nx = -slope_u * bump
            ny = -slope_v * bump
            inv_length = 1.0 / math.sqrt(nx * nx + ny * ny + 1.0)
            out[index] = to_byte(nx * inv_length * 0.5 + 0.5)
            out[index + 1] = to_byte(ny * inv_length * 0.5 + 0.5)
            out[index + 2] = to_byte(inv_length * 0.5 + 0.5)
            index += 3
    return out


def encode_orm(ao, roughness, width: int, height_px: int) -> bytes:
    out = bytearray(width * height_px * 3)
    index = 0
    for pixel in range(width * height_px):
        out[index] = to_byte(ao[pixel])
        out[index + 1] = to_byte(roughness[pixel])
        out[index + 2] = 0
        index += 3
    return out


# ---------------------------------------------------------------------------
# 外竹壁（竹青）
# ---------------------------------------------------------------------------
WALL_DEEP = (0.470, 0.530, 0.290)
WALL_BASE = (0.655, 0.700, 0.450)
WALL_LIGHT = (0.790, 0.810, 0.600)
WALL_POWDER = (0.870, 0.875, 0.800)
NODE_DARK = (0.500, 0.462, 0.262)
NODE_RIM = (0.800, 0.778, 0.606)

# 节环的尺寸（厘米），与 FBambooGeometry 里的 CollarWidth / 采样范围对齐
NODE_COLLAR_WIDTH_CM = 4.2
NODE_CREST_WIDTH_CM = 0.9
NODE_SCAR_OFFSET_CM = 2.6
NODE_SCAR_WIDTH_CM = 0.55
NODE_POWDER_OFFSET_CM = 5.4
NODE_POWDER_WIDTH_CM = 2.2


def build_outer_wall(output: Path, width: int, u_repeat_cm: float, bay_cm: float,
                     seed: int, bump: float) -> None:
    # 一个 V 单位 = 一个节间，所以贴图高度按「节间 : 周长」取，纹路横竖密度才一致
    height_px = max(64, int(round(width * bay_cm / u_repeat_cm / 8.0)) * 8)
    count = width * height_px

    # 纵向纤维越细、越"长"；横向的块状色差要按世界比例拉开格子，才不会被拉成竖条
    broad_ratio = bay_cm / u_repeat_cm
    blotch = TilingNoise(seed + 11, 4, max(2, int(round(4 * broad_ratio))))
    fibre_fine = TilingNoise(seed + 12, 127, 3)
    fibre_mid = TilingNoise(seed + 13, 43, 2)
    fibre_broad = TilingNoise(seed + 14, 13, 2)
    powder_noise = TilingNoise(seed + 16, 9, max(2, int(round(9 * broad_ratio))))

    # 只在节环附近出现的几层噪声：绕圈方向的细碎色差、各向同性的颗粒、极细斑点，
    # 以及节环特有的横向细纹（纤维被拉紧后近水平的纹路）
    node_streak = TilingNoise(seed + 17, 173, 1)
    node_grain = TilingNoise(seed + 18, 137, max(2, int(round(137 * broad_ratio))))
    node_fleck = TilingNoise(seed + 19, 251, 3)
    node_lines = TilingNoise(seed + 20, 5, max(8, int(round(157 * broad_ratio))))

    albedo = bytearray(count * 3)
    height = array("f", itertools.repeat(0.0, count))
    roughness = array("f", itertools.repeat(0.0, count))
    ao = array("f", itertools.repeat(0.0, count))

    inv_w = 1.0 / width
    inv_h = 1.0 / height_px
    pixel = 0
    for y in range(height_px):
        v = y * inv_h
        v_cm = v * bay_cm
        # 节在 V = 0 与 V = 1 上（贴图接缝处），节间的中点是两个节的正中间
        node_distance = min(v_cm, bay_cm - v_cm)

        collar = math.exp(-(node_distance / NODE_COLLAR_WIDTH_CM) ** 2)
        crest = math.exp(-(node_distance / NODE_CREST_WIDTH_CM) ** 2)
        scar = math.exp(-((node_distance - NODE_SCAR_OFFSET_CM) / NODE_SCAR_WIDTH_CM) ** 2)
        powder_band = math.exp(-((node_distance - NODE_POWDER_OFFSET_CM) / NODE_POWDER_WIDTH_CM) ** 2)

        for x in range(width):
            u = x * inv_w

            w = blotch.sample(u, v)
            f1 = fibre_fine.sample(u, v)
            f2 = fibre_mid.sample(u, v)
            f3 = fibre_broad.sample(u, v)
            pn = powder_noise.sample(u, v)

            # 竹青整体偏浅偏黄绿：纤维只带一点点明暗，不能压成条纹很重的深绿
            tone = clamp01(0.56 + 0.13 * (f1 - 0.5) + 0.15 * (f2 - 0.5)
                           + 0.17 * (f3 - 0.5) + 0.06 * (w - 0.5))

            # 节环上纤维被拉紧，色差在绕圈方向被压平、整体偏暗偏褐
            streak = node_streak.sample(u, v) if collar > 0.01 else 0.0
            grain = node_grain.sample(u, v) if collar > 0.01 else 0.0
            fleck = node_fleck.sample(u, v) if collar > 0.01 else 0.0
            lines = node_lines.sample(u, v) if collar > 0.01 else 0.5
            if collar > 0.01:
                tone = mix(tone, clamp01(0.34 + 0.34 * streak + 0.26 * (grain - 0.5)
                                         + 0.10 * (lines - 0.5)),
                           collar * 0.75)
                if powder_band > 0.01:
                    tone = clamp01(tone - 0.08 * powder_band)

            if tone < 0.5:
                t = tone * 2.0
                red = mix(WALL_DEEP[0], WALL_BASE[0], t)
                green = mix(WALL_DEEP[1], WALL_BASE[1], t)
                blue = mix(WALL_DEEP[2], WALL_BASE[2], t)
            else:
                t = (tone - 0.5) * 2.0
                red = mix(WALL_BASE[0], WALL_LIGHT[0], t)
                green = mix(WALL_BASE[1], WALL_LIGHT[1], t)
                blue = mix(WALL_BASE[2], WALL_LIGHT[2], t)

            if collar > 0.01:
                # 1) 整圈节环偏深偏褐，深浅与冷暖都随噪声起伏，不是一个死板的色带
                node_mix = clamp01(collar * (0.34 + 0.26 * grain + 0.20 * streak))
                red = mix(red, NODE_DARK[0] * (0.92 + 0.16 * grain), node_mix)
                green = mix(green, NODE_DARK[1] * (0.92 + 0.16 * grain), node_mix)
                blue = mix(blue, NODE_DARK[2] * (0.90 + 0.20 * streak), node_mix)

                # 2) 节脊上一圈蜡质光泽：断断续续、粗细不一，而不是一条均匀的白线
                rim = crest * (0.10 + 0.34 * streak) * (0.65 + 0.55 * grain)
                red = mix(red, NODE_RIM[0], rim)
                green = mix(green, NODE_RIM[1], rim)
                blue = mix(blue, NODE_RIM[2], rim)

                # 3) 竹箨痕：节环上下一圈细而深的沟，位置随绕圈方向轻微起伏
                scar_wave = math.exp(-((node_distance - NODE_SCAR_OFFSET_CM * (0.85 + 0.3 * streak))
                                       / NODE_SCAR_WIDTH_CM) ** 2)
                if scar_wave > 0.01:
                    darken = 1.0 - 0.20 * scar_wave * (0.55 + 0.45 * streak)
                    red *= darken
                    green *= darken
                    blue *= darken

                # 4) 极细斑点：节环上的小疣点，近看才有
                speck = clamp01((fleck - 0.72) * 3.2)
                if speck > 0.0:
                    red = mix(red, NODE_DARK[0] * 0.8, speck * 0.35 * collar)
                    green = mix(green, NODE_DARK[1] * 0.8, speck * 0.35 * collar)
                    blue = mix(blue, NODE_DARK[2] * 0.8, speck * 0.35 * collar)
            # 竹粉：节附近常见的灰白粉霜，用各向同性的块状噪声做斑（别拉成竖条）
            powder = smoothstep(0.64, 0.90, pn * 0.72 + w * 0.28) * 0.26
            powder = clamp01(powder + powder_band * 0.12)
            red = mix(red, WALL_POWDER[0], powder)
            green = mix(green, WALL_POWDER[1], powder)
            blue = mix(blue, WALL_POWDER[2], powder)

            # 稀疏的细小暗斑（跟着纤维走向），让表面别太干净
            freckle = clamp01((f1 - 0.945) * 12.0)
            if freckle > 0.0:
                darken = 1.0 - 0.13 * freckle
                red *= darken
                green *= darken
                blue *= darken

            albedo[pixel * 3] = to_byte(red)
            albedo[pixel * 3 + 1] = to_byte(green)
            albedo[pixel * 3 + 2] = to_byte(blue)

            # 高度：纤维沟槽 + 竹粉微微鼓起 + 节环隆起 / 节脊 / 竹箨痕 / 横向细纹（厘米）
            height[pixel] = (0.080 * f1 + 0.080 * f2 + 0.060 * f3 + 0.055 * powder
                             - 0.045 * freckle
                             + 0.100 * collar + 0.070 * crest - 0.070 * scar
                             + 0.035 * collar * (lines - 0.5)
                             + 0.025 * collar * (streak - 0.5))

            # 节环是蜡质的，节脊更亮更滑；竹箨沟里更糙也更暗
            roughness[pixel] = clamp01(0.36 + 0.07 * (1.0 - f2) + 0.05 * powder + 0.08 * freckle
                                       - 0.14 * crest - 0.05 * collar + 0.14 * scar)
            ao[pixel] = clamp01(0.94 + 0.06 * tone - 0.20 * scar + 0.04 * crest)

            pixel += 1

    cell_cm = u_repeat_cm / width
    write_png(output / "T_BambooOuter_D.png", width, height_px, bytes(albedo))
    write_png(output / "T_BambooOuter_N.png", width, height_px,
              encode_normal(height, width, height_px, cell_cm, bump, wrap=True))
    write_png(output / "T_BambooOuter_ORM.png", width, height_px,
              encode_orm(ao, roughness, width, height_px))
    return width, height_px


# ---------------------------------------------------------------------------
# 竹截面（断面）
# ---------------------------------------------------------------------------
CUT_GRAIN = (0.800, 0.720, 0.520)
CUT_DARK = (0.612, 0.518, 0.332)
CUT_DOT = (0.462, 0.352, 0.198)
CUT_SKIN = (0.355, 0.400, 0.215)
CUT_BORE = (0.872, 0.822, 0.652)


def splat_dots(dot: array, size: int, spacing: float, seed: int) -> None:
    """在圆盘内撒维管束点：带抖动的方格 + 圆形软核，取 max 叠加。"""
    rng = random.Random(seed)
    # 一大块一大块的疏密变化：真实断面上的维管束不是均匀铺开的
    density = TilingNoise(seed + 7, 9, 9)
    edge = 0.5 - spacing * 0.55
    cells = int(math.ceil(1.0 / spacing)) + 2

    for j in range(-1, cells):
        base_y = (j + 0.5) * spacing - 0.5
        for i in range(-1, cells):
            base_x = (i + 0.5) * spacing - 0.5
            cx = base_x + (rng.random() - 0.5) * spacing * 0.7
            cy = base_y + (rng.random() - 0.5) * spacing * 0.7
            radius = (cx * cx + cy * cy) ** 0.5
            if radius > edge:
                continue

            crowd = density.sample(cx + 0.5, cy + 0.5)
            if rng.random() > 0.22 + 0.86 * crowd:
                continue

            # 靠近外壁的点略小、更密，中心（隔膜部分）的点更小更淡
            size_scale = 0.72 + 0.42 * rng.random() + 0.16 * smoothstep(0.30, 0.46, radius)
            dot_radius = spacing * 0.26 * size_scale * (0.75 + 0.45 * crowd)
            strength = 0.85 + 0.15 * rng.random()

            px = int((cx + 0.5) * size)
            py = int((cy + 0.5) * size)
            radius_px = max(1.0, dot_radius * size)
            reach = int(radius_px) + 1
            x0 = max(0, px - reach)
            x1 = min(size - 1, px + reach)
            y0 = max(0, py - reach)
            y1 = min(size - 1, py + reach)
            inverse = 1.0 / (radius_px * radius_px)

            for yy in range(y0, y1 + 1):
                dy = yy + 0.5 - py
                dy2 = dy * dy
                row = yy * size
                for xx in range(x0, x1 + 1):
                    dx = xx + 0.5 - px
                    distance = (dx * dx + dy2) * inverse
                    if distance >= 1.0:
                        continue
                    weight = (1.0 - distance) * strength
                    if weight > dot[row + xx]:
                        dot[row + xx] = weight


def build_cut_section(output: Path, size: int, radius_cm: float, wall_cm: float,
                      seed: int, bump: float) -> None:
    count = size * size
    spacing = 0.0105
    inner_uv = 0.5 * max(0.0, radius_cm - wall_cm) / radius_cm

    dot = array("f", itertools.repeat(0.0, count))
    splat_dots(dot, size, spacing, seed + 21)

    # 径向纤维：角度方向高频、半径方向低频，天然就是从中心射出的纹路
    fibre = TilingNoise(seed + 22, 240, 2)
    fibre_wide = TilingNoise(seed + 23, 41, 1)

    albedo = bytearray(count * 3)
    height = array("f", itertools.repeat(0.0, count))
    roughness = array("f", itertools.repeat(0.0, count))
    ao = array("f", itertools.repeat(0.0, count))

    inv = 1.0 / size
    pixel = 0
    for y in range(size):
        dy = (y + 0.5) * inv - 0.5
        for x in range(size):
            dx = (x + 0.5) * inv - 0.5
            radius = math.sqrt(dx * dx + dy * dy)

            if radius > 0.5:
                # 圆盘之外用外圈颜色填满，避免双线性采样把背景混进来；
                # 高度也取外圈的值，不然圆盘边缘的法线上会出现一道假台阶
                albedo[pixel * 3] = to_byte(CUT_SKIN[0])
                albedo[pixel * 3 + 1] = to_byte(CUT_SKIN[1])
                albedo[pixel * 3 + 2] = to_byte(CUT_SKIN[2])
                height[pixel] = -0.014
                roughness[pixel] = 0.52
                ao[pixel] = 0.72
                pixel += 1
                continue

            angle_u = (math.atan2(dy, dx) * 0.15915494309189535) % 1.0
            # 越靠近圆心，径向纤维越收敛：把角向变化压掉，中心才不会炸成一团星芒
            radial_contrast = 0.12 + 0.88 * smoothstep(0.03, 0.30, radius)
            s = 0.5 + (fibre.sample(angle_u, radius * 1.6) - 0.5) * radial_contrast
            s2 = fibre_wide.sample(angle_u, radius * 1.6)

            # 同心细纹（竹材断面上一圈圈的颜色起伏）
            rings = 0.5 + 0.5 * math.sin(radius * TAU * 26.0 + s2 * 4.0)

            dot_mask = dot[pixel] * smoothstep(0.14, 0.34, radius)

            tone = clamp01(0.44 + 0.40 * s + 0.16 * rings)
            red = mix(CUT_DARK[0], CUT_GRAIN[0], tone)
            green = mix(CUT_DARK[1], CUT_GRAIN[1], tone)
            blue = mix(CUT_DARK[2], CUT_GRAIN[2], tone)

            # 维管束断面：小褐点
            red = mix(red, CUT_DOT[0], dot_mask * 0.80)
            green = mix(green, CUT_DOT[1], dot_mask * 0.80)
            blue = mix(blue, CUT_DOT[2], dot_mask * 0.80)

            # 中心（隔膜）比管壁断面更浅、更干净
            bore = smoothstep(inner_uv * 1.05, inner_uv * 0.40, radius) * 0.24
            red = mix(red, CUT_BORE[0], bore)
            green = mix(green, CUT_BORE[1], bore)
            blue = mix(blue, CUT_BORE[2], bore)

            # 最外圈是竹青侧壁的断面，偏暗偏绿（真实竹皮只有零点几毫米）
            skin = smoothstep(0.4915, 0.4995, radius)
            red = mix(red, CUT_SKIN[0], skin)
            green = mix(green, CUT_SKIN[1], skin)
            blue = mix(blue, CUT_SKIN[2], skin)

            albedo[pixel * 3] = to_byte(red)
            albedo[pixel * 3 + 1] = to_byte(green)
            albedo[pixel * 3 + 2] = to_byte(blue)

            # 断面整体比竹青粗糙，点处略微凹陷
            height[pixel] = 0.008 * s + 0.004 * rings - 0.012 * dot_mask - 0.020 * skin
            roughness[pixel] = clamp01(0.60 + 0.10 * s - 0.05 * dot_mask + 0.10 * skin)
            ao[pixel] = clamp01(1.0 - 0.22 * dot_mask - 0.30 * skin + 0.05 * s2)

            pixel += 1

    cell_cm = 2.0 * radius_cm / size
    write_png(output / "T_BambooCut_D.png", size, size, bytes(albedo))
    write_png(output / "T_BambooCut_N.png", size, size,
              encode_normal(height, size, size, cell_cm, bump, wrap=False))
    write_png(output / "T_BambooCut_ORM.png", size, size,
              encode_orm(ao, roughness, size, size))
    return size, size


# ---------------------------------------------------------------------------
# 入口
# ---------------------------------------------------------------------------
def parse_arguments(argv=None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="程序化生成竹子的外竹壁与竹截面贴图（_D / _N / _ORM）。")
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT,
                        help=f"输出目录，默认 {DEFAULT_OUTPUT}")
    parser.add_argument("--seed", type=int, default=20240607, help="随机种子，换个种子就是另一根竹子")
    parser.add_argument("--width", type=int, default=512, help="外竹壁贴图宽度（高度按 UV 比例自动算）")
    parser.add_argument("--cut-size", type=int, default=1024, help="竹截面贴图边长")
    parser.add_argument("--radius", type=float, default=DEFAULT_RADIUS_CM, help="竹子半径（厘米），默认 5")
    parser.add_argument("--wall", type=float, default=DEFAULT_WALL_CM, help="壁厚（厘米），默认 0.6")
    parser.add_argument("--height", type=float, default=DEFAULT_HEIGHT_CM,
                        help=f"整根竹子的高度（厘米），默认 {DEFAULT_HEIGHT_CM:g}，只用来算节间长度")
    parser.add_argument("--nodes", type=int, default=DEFAULT_NODE_COUNT,
                        help=f"节数，默认 {DEFAULT_NODE_COUNT}，只用来算节间长度")
    parser.add_argument("--bay", type=float, default=0.0,
                        help="直接指定节间长度（厘米）；给了就忽略 --height/--nodes")
    parser.add_argument("--bump", type=float, default=1.0, help="法线强度倍率，1 为按真实高度场")
    parser.add_argument("--only", choices=("all", "outer", "cut"), default="all", help="只生成其中一类")
    return parser.parse_args(argv)


def main(argv=None) -> int:
    arguments = parse_arguments(argv)
    output = arguments.output.resolve()
    if arguments.width < 32 or arguments.cut_size < 64:
        print("贴图尺寸太小", file=sys.stderr)
        return 2

    bay_cm = arguments.bay if arguments.bay > 0.0 else arguments.height / max(arguments.nodes, 1)
    if bay_cm <= 0.0:
        print("节间长度必须为正", file=sys.stderr)
        return 2

    u_repeat_cm = TAU * arguments.radius

    print(f"输出目录: {output}")
    if arguments.only in ("all", "outer"):
        width, height = build_outer_wall(output, arguments.width, u_repeat_cm, bay_cm,
                                         arguments.seed, arguments.bump)
        print(f"外竹壁: {width}x{height}（U 一圈 {u_repeat_cm:.2f} cm，"
              f"V 一个节间 {bay_cm:.2f} cm，节环画在 V = 0 / 1 的接缝上）")
    if arguments.only in ("all", "cut"):
        size, _ = build_cut_section(output, arguments.cut_size, arguments.radius, arguments.wall,
                                    arguments.seed, arguments.bump)
        print(f"竹截面: {size}x{size}（圆盘半径 0.5 = 外壁 {arguments.radius:.2f} cm，"
              f"内壁 UV 半径 {0.5 * (arguments.radius - arguments.wall) / arguments.radius:.3f}）")

    print("完成。导入 UE 时：_D 用 sRGB；_N 压缩设为 Normalmap；_ORM 关掉 sRGB（R=AO G=Roughness B=Metallic）。")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
