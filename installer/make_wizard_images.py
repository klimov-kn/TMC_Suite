# -*- coding: utf-8 -*-
"""
make_wizard_images.py — картинки мастера установки TMC Suite (Qt6).

Номер версии на картинках берётся из AppVer в TMC_Suite_Qt6.iss и записывается в
assets/version.txt; установщик с другим номером не соберётся. После смены AppVer
запустите этот сценарий.

Рисует в палитре программ пакета (тёмная тема):
  assets/wizard-large-<W>x<H>.png  — большая картинка слева на страницах
                                     «Приветствие» и «Завершение» (164:314);
  assets/wizard-small-<N>.png      — маленькая картинка в правом верхнем углу;
  assets/wizard-back-<W>x<H>.png   — фон всех страниц мастера (497:360).
Каждая картинка — в нескольких размерах под разные DPI (Inno Setup сам
выбирает подходящий).

Источник иконок: ../src/resources/icons/app/*_256.png (иконки программ, вариант A).
Шрифты: ../src/resources/fonts/ (Inter, JetBrains Mono).

Запуск:  python make_wizard_images.py      (нужен Pillow)
"""
import os
import re
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, ".."))
ICONS = os.path.join(ROOT, "src", "resources", "icons", "app")
FONTS = os.path.join(ROOT, "src", "resources", "fonts")
OUT = os.path.join(HERE, "assets")

with open(os.path.join(HERE, "TMC_Suite_Qt6.iss"), encoding="utf-8-sig") as _f:
    VERSION = re.search(r'#define\s+AppVer\s+"([^"]+)"', _f.read()).group(1)

# --- палитра (как у сайта и программ пакета) ---
BG = (0x0a, 0x0e, 0x16)
SURFACE = (0x13, 0x1a, 0x28)
LINE = (0x24, 0x30, 0x49)
TEXT = (0xe7, 0xee, 0xf7)
TEXT_DIM = (0x9f, 0xb0, 0xc8)
ACCENT = (0x34, 0xe3, 0xc4)
ACCENT2 = (0xb0, 0x7c, 0xff)
ACCENT3 = (0xff, 0xcf, 0x5c)

SS = 3  # суперсэмплинг: рисуем крупнее и уменьшаем — ровные края


def font(name, size):
    return ImageFont.truetype(os.path.join(FONTS, name), max(1, int(round(size))))


def vgradient(w, h, top, bottom):
    img = Image.new("RGB", (w, h), top)
    d = ImageDraw.Draw(img)
    for y in range(h):
        t = y / max(1, h - 1)
        c = tuple(int(top[i] + (bottom[i] - top[i]) * t) for i in range(3))
        d.line([(0, y), (w, y)], fill=c)
    return img.convert("RGBA")


def hgradient(w, h, left, right):
    img = Image.new("RGB", (w, h), left)
    d = ImageDraw.Draw(img)
    for x in range(w):
        t = x / max(1, w - 1)
        c = tuple(int(left[i] + (right[i] - left[i]) * t) for i in range(3))
        d.line([(x, 0), (x, h)], fill=c)
    return img.convert("RGBA")


def glow(base, cx, cy, r, color, alpha):
    """Мягкое цветное свечение (размытый круг)."""
    w, h = base.size
    layer = Image.new("RGBA", (w, h), color + (0,))
    m = Image.new("L", (w, h), 0)
    ImageDraw.Draw(m).ellipse([cx - r, cy - r, cx + r, cy + r], fill=alpha)
    m = m.filter(ImageFilter.GaussianBlur(r * 0.55))
    layer.putalpha(m)
    base.alpha_composite(layer)


def grid(base, step, color, alpha, fade=None):
    """Тонкая сетка (как фон сайта); fade(x, y) -> 0..1 — маска затухания."""
    w, h = base.size
    layer = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    lw = max(1, int(round(step / 48)))
    x = 0.0
    while x <= w:
        d.line([(int(x), 0), (int(x), h)], fill=color + (alpha,), width=lw)
        x += step
    y = 0.0
    while y <= h:
        d.line([(0, int(y)), (w, int(y))], fill=color + (alpha,), width=lw)
        y += step
    if fade is not None:
        m = Image.new("L", (w, h), 0)
        px = m.load()
        for yy in range(0, h):
            for xx in range(0, w, 4):
                v = int(255 * max(0.0, min(1.0, fade(xx / w, yy / h))))
                for k in range(4):
                    if xx + k < w:
                        px[xx + k, yy] = v
        a = layer.getchannel("A")
        from PIL import ImageChops
        layer.putalpha(ImageChops.multiply(a, m))
    base.alpha_composite(layer)


def gradient_text(base, xy, text, fnt, c1, c2, anchor="la"):
    """Текст с горизонтальным градиентом c1 -> c2."""
    w, h = base.size
    m = Image.new("L", (w, h), 0)
    ImageDraw.Draw(m).text(xy, text, font=fnt, fill=255, anchor=anchor)
    bbox = m.getbbox()
    if not bbox:
        return
    x0, y0, x1, y1 = bbox
    g = hgradient(x1 - x0, y1 - y0, c1, c2)
    layer = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    layer.paste(g, (x0, y0))
    layer.putalpha(m)
    base.alpha_composite(layer)


def shadow_under(base, box, radius, alpha=150):
    x0, y0, x1, y1 = box
    m = Image.new("L", base.size, 0)
    ImageDraw.Draw(m).rounded_rectangle([x0, y0 + radius * 0.25, x1, y1 + radius * 0.35],
                                        radius=radius, fill=alpha)
    m = m.filter(ImageFilter.GaussianBlur(radius * 0.6))
    layer = Image.new("RGBA", base.size, (0, 0, 0, 0))
    layer.putalpha(m)
    base.alpha_composite(layer)


def load_icon(name):
    return Image.open(os.path.join(ICONS, name + "_256.png")).convert("RGBA")


# ---------------------------------------------------------------------------
#  Большая картинка (слева на «Приветствии» и «Завершении»), пропорция 164:314
# ---------------------------------------------------------------------------
def make_large(W, H):
    w, h = W * SS, H * SS
    f = w / 202.0  # базовая разметка — в единицах картинки 202x386
    img = vgradient(w, h, SURFACE, BG)
    grid(img, 16 * f, LINE, 70, fade=lambda x, y: 0.15 + 0.85 * y)
    glow(img, int(185 * f), int(70 * f), int(95 * f), ACCENT2, 70)
    glow(img, int(20 * f), int(345 * f), int(110 * f), ACCENT, 55)

    # заголовок
    d = ImageDraw.Draw(img)
    d.text((int(18 * f), int(42 * f)), "TMC Suite", font=font("Inter-ExtraBold.ttf", 25 * f),
           fill=TEXT, anchor="ls")
    gradient_text(img, (int(16 * f), int(94 * f)), VERSION, font("Inter-ExtraBold.ttf", 50 * f),
                  ACCENT, ACCENT2, anchor="ls")
    d.text((int(19 * f), int(112 * f)), "Qt6 · Windows x64", font=font("JetBrainsMono-Regular.ttf", 9.5 * f),
           fill=TEXT_DIM, anchor="ls")
    d.line([(int(19 * f), int(122 * f)), (int(60 * f), int(122 * f))], fill=ACCENT3,
           width=max(1, int(round(2 * f))))

    # соты из иконок программ: 2 — 3 — 2
    rows = [["planarrt_h", "planarrt_x"],
            ["tmcgrout", "tmcros", "tmc_dn"],
            ["fieldview", "tpldesigner"]]
    s = 56 * f          # размер иконки
    gap = 6 * f
    y = 142 * f
    for row in rows:
        rw = len(row) * s + (len(row) - 1) * gap
        x = (w - rw) / 2.0
        for name in row:
            ic = load_icon(name).resize((int(s), int(s)), Image.LANCZOS)
            shadow_under(img, (int(x), int(y), int(x + s), int(y + s)), int(s * 0.18), 170)
            img.alpha_composite(ic, (int(x), int(y)))
            x += s + gap
        y += s + gap * 0.6

    # подпись внизу
    d = ImageDraw.Draw(img)
    d.text((w // 2, int(368 * f)), "tamic.ru", font=font("JetBrainsMono-Regular.ttf", 9 * f),
           fill=TEXT_DIM, anchor="ms")

    # правая граница — тонкая линия, отделяет картинку от страницы
    d.line([(w - SS, 0), (w - SS, h)], fill=LINE, width=SS)
    return img.resize((W, H), Image.LANCZOS).convert("RGB")


# ---------------------------------------------------------------------------
#  Маленькая картинка (правый верхний угол), квадрат
# ---------------------------------------------------------------------------
def make_small(N):
    n = N * 8
    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    pad = int(n * 0.05)
    r = int(n * 0.22)
    box = [pad, pad, n - pad, n - pad]
    # плитка: как у иконок программ — тёмный градиент и тонкая рамка
    tile = vgradient(n, n, (0x2a, 0x35, 0x50), (0x0f, 0x14, 0x20))
    m = Image.new("L", (n, n), 0)
    ImageDraw.Draw(m).rounded_rectangle(box, radius=r, fill=255)
    tile.putalpha(m)
    img.alpha_composite(tile)
    glow(img, int(n * 0.78), int(n * 0.22), int(n * 0.30), ACCENT2, 60)
    # обрезка свечения по плитке
    a = img.getchannel("A")
    from PIL import ImageChops
    img.putalpha(ImageChops.multiply(a, m))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle(box, radius=r, outline=(0x3a, 0x48, 0x68), width=max(1, n // 64))
    gradient_text(img, (n // 2, int(n * 0.50)), "TMC", font("Inter-ExtraBold.ttf", n * 0.30),
                  ACCENT, ACCENT2, anchor="ms")
    d.text((n // 2, int(n * 0.78)), VERSION, font=font("Inter-Bold.ttf", n * 0.22),
           fill=ACCENT3, anchor="ms")
    return img.resize((N, N), Image.LANCZOS)


# ---------------------------------------------------------------------------
#  Фон страниц мастера, пропорция 497:360. Очень сдержанный — под текстом.
# ---------------------------------------------------------------------------
def make_back(W, H):
    img = Image.new("RGBA", (W, H), BG + (255,))
    f = W / 596.0
    grid(img, 24 * f, LINE, 40, fade=lambda x, y: max(0.0, (x - 0.35) / 0.65) * (0.3 + 0.7 * y))
    glow(img, int(560 * f), int(-10 * f), int(170 * f), ACCENT2, 34)
    glow(img, int(40 * f), int(450 * f), int(170 * f), ACCENT, 22)
    return img.convert("RGB")


def main():
    os.makedirs(OUT, exist_ok=True)
    made = []
    # 100%, 125%, 150%, 200%, 250%
    for W, H in [(202, 386), (269, 515), (336, 643), (430, 824), (534, 1022)]:
        p = os.path.join(OUT, "wizard-large-%dx%d.png" % (W, H))
        make_large(W, H).save(p, optimize=True)
        made.append(p)
    for N in [58, 77, 97, 124, 159]:
        p = os.path.join(OUT, "wizard-small-%d.png" % N)
        make_small(N).save(p, optimize=True)
        made.append(p)
    for W, H in [(596, 432), (796, 576), (994, 720), (1272, 922)]:
        p = os.path.join(OUT, "wizard-back-%dx%d.png" % (W, H))
        make_back(W, H).save(p, optimize=True)
        made.append(p)
    with open(os.path.join(OUT, "version.txt"), "w", encoding="ascii", newline="") as f:
        f.write(VERSION)
    for p in made:
        print(os.path.relpath(p, HERE))


if __name__ == "__main__":
    main()
