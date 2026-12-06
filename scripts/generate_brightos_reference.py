#!/usr/bin/env python3
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

WIDTH = 600
HEIGHT = 900
FONT = "/System/Library/Fonts/Hiragino Sans GB.ttc"
FONT_BOLD = "/System/Library/Fonts/Supplemental/Arial Bold.ttf"


def text_font(size, bold=False):
    return ImageFont.truetype(FONT_BOLD if bold else FONT, size)


def new_panel():
    return Image.new("RGB", (WIDTH, HEIGHT), "#edf0ef")


def draw_status(draw):
    draw.line((30, 58, WIDTH - 30, 58), fill="#a6adab", width=2)
    draw.text((32, 16), "BrightOS", font=text_font(24, True), fill="#303433")
    draw.text((WIDTH - 108, 17), "92%", font=text_font(22, True), fill="#303433")
    draw.rectangle((WIDTH - 50, 22, WIDTH - 24, 39), outline="#303433", width=2)
    draw.rectangle((WIDTH - 22, 27, WIDTH - 18, 34), fill="#303433")


def reading_panel():
    image = new_panel()
    draw = ImageDraw.Draw(image)
    draw_status(draw)
    draw.text((48, 92), "引子", font=text_font(60), fill="#202423")
    lines = [
        "在安静的墨水屏上，BrightOS 把阅读",
        "重新变成一件简单的事。没有干扰，",
        "没有多余的动画，只有清晰的文字、",
        "可靠的翻页，以及随时可以继续的进度。",
        "",
        "Powered by BrightWeb Dev Team",
    ]
    y = 185
    for line in lines:
        draw.text((48, y), line, font=text_font(27), fill="#303433")
        y += 49
    return image


def home_panel(root):
    image = new_panel()
    draw = ImageDraw.Draw(image)
    draw_status(draw)
    for y in range(100, 850, 38):
        for x in range(40, 570, 38):
            draw.ellipse((x, y, x + 3, y + 3), fill="#c4cac8")
    logo = Image.open(root / "src/images/Logo120.png").convert("RGB").resize((190, 190), Image.Resampling.LANCZOS)
    image.paste(logo, ((WIDTH - 190) // 2, 145))
    draw.text((WIDTH // 2, 382), "BrightOS", anchor="mm", font=text_font(70, True), fill="#202423")
    draw.text((WIDTH // 2, 448), "READ  •  SYNC  •  FOCUS", anchor="mm", font=text_font(25, True), fill="#555b59")
    items = [("继续阅读", "引子"), ("浏览文件", "EPUB / TXT / XTC"), ("文件传输", "Wi-Fi"), ("设置", "显示与阅读")]
    y = 515
    for title, detail in items:
        draw.rounded_rectangle((62, y, WIDTH - 62, y + 68), radius=8, outline="#8f9694", width=2, fill="#f8f9f8")
        draw.text((86, y + 17), title, font=text_font(27), fill="#252928")
        draw.text((WIDTH - 82, y + 20), detail, anchor="ra", font=text_font(20), fill="#656b69")
        y += 82
    return image


def about_panel():
    image = new_panel()
    draw = ImageDraw.Draw(image)
    draw_status(draw)
    draw.text((42, 88), "关于 BrightOS", font=text_font(43), fill="#202423")
    root = Path(__file__).resolve().parents[1]
    avatar = Image.open(root / "src/images/DeveloperAvatar120.png").convert("RGB").resize((132, 132), Image.Resampling.LANCZOS)
    bright_avatar = Image.open(root / "src/images/Logo120.png").convert("RGB").resize((132, 132), Image.Resampling.LANCZOS)
    image.paste(avatar, (132, 145))
    image.paste(bright_avatar, (336, 145))
    draw.text((198, 310), "大猫Leopard", anchor="mm", font=text_font(25), fill="#272b2a")
    draw.text((402, 310), "Bright", anchor="mm", font=text_font(25), fill="#272b2a")
    draw.text((WIDTH // 2, 355), "BrightOS 开发者", anchor="mm", font=text_font(28), fill="#272b2a")
    rows = [("设备型号", "BrightWeb eBook"), ("芯片", "ESP32-S3"), ("SD卡（已用）", "6.4 GB / 32.0 GB"),
            ("版本", "1.2.0"), ("团队", "BrightWeb Dev Team")]
    y = 430
    for label, value in rows:
        draw.text((44, y), label, font=text_font(24), fill="#6a706e")
        draw.text((WIDTH - 44, y), value, anchor="ra", font=text_font(30, True), fill="#272b2a")
        draw.line((44, y + 48, WIDTH - 44, y + 48), fill="#c0c5c3", width=2)
        y += 76
    return image


def library_panel():
    image = new_panel()
    draw = ImageDraw.Draw(image)
    draw_status(draw)
    draw.text((42, 88), "我的书库", font=text_font(45), fill="#202423")
    books = [("引子", "继续阅读  ·  36%"), ("银河系漫游指南", "EPUB  ·  12%"),
             ("设计系统手册", "EPUB  ·  未读"), ("夜航", "TXT  ·  78%")]
    y = 165
    for index, (title, meta) in enumerate(books):
        draw.rounded_rectangle((38, y, WIDTH - 38, y + 132), radius=8, fill="#f8f9f8", outline="#aeb4b2", width=2)
        draw.rectangle((60, y + 20, 128, y + 112), fill=["#343938", "#626866", "#8a908e", "#474c4b"][index])
        draw.text((154, y + 25), title, font=text_font(29), fill="#252928")
        draw.text((154, y + 73), meta, font=text_font(22), fill="#676d6b")
        y += 150
    draw.text((WIDTH // 2, 820), "BrightOS  ·  Powered by BrightWeb Dev Team", anchor="mm", font=text_font(19), fill="#555b59")
    return image


def solve(matrix, target):
    size = len(target)
    for column in range(size):
        pivot = max(range(column, size), key=lambda row: abs(matrix[row][column]))
        matrix[column], matrix[pivot] = matrix[pivot], matrix[column]
        target[column], target[pivot] = target[pivot], target[column]
        scale = matrix[column][column]
        for index in range(column, size):
            matrix[column][index] /= scale
        target[column] /= scale
        for row in range(size):
            if row == column:
                continue
            factor = matrix[row][column]
            for index in range(column, size):
                matrix[row][index] -= factor * matrix[column][index]
            target[row] -= factor * target[column]
    return target


def perspective_coefficients(destination):
    source = [(0, 0), (WIDTH, 0), (WIDTH, HEIGHT), (0, HEIGHT)]
    matrix = []
    target = []
    for (x, y), (u, v) in zip(destination, source):
        matrix.extend(([x, y, 1, 0, 0, 0, -u * x, -u * y], [0, 0, 0, x, y, 1, -v * x, -v * y]))
        target.extend((u, v))
    return solve(matrix, target)


def paste_panel(canvas, panel, destination):
    coefficients = perspective_coefficients(destination)
    warped = panel.transform(canvas.size, Image.Transform.PERSPECTIVE, coefficients, Image.Resampling.BICUBIC)
    mask = Image.new("L", panel.size, 255).transform(canvas.size, Image.Transform.PERSPECTIVE, coefficients, Image.Resampling.BICUBIC)
    canvas.paste(warped, (0, 0), mask)


def main():
    root = Path(__file__).resolve().parents[1]
    canvas = Image.new("RGB", (2048, 1024), "white")
    destinations = [[(82, 118), (480, 82), (574, 826), (157, 874)], [(596, 105), (1007, 115), (1011, 849), (583, 837)],
                    [(1038, 124), (1424, 111), (1454, 843), (1044, 852)], [(1570, 99), (1954, 125), (1899, 850), (1504, 807)]]
    draw = ImageDraw.Draw(canvas)
    for destination in destinations:
        shadow = [(x + 12, y + 18) for x, y in destination]
        frame = [(x + (-25 if index in (0, 3) else 25), y + (-30 if index in (0, 1) else 38))
                 for index, (x, y) in enumerate(destination)]
        draw.polygon(shadow, fill="#d9dcdb")
        draw.polygon(frame, fill="#f1f2f2", outline="#bcc1bf", width=4)
    for panel, destination in zip((reading_panel(), home_panel(root), about_panel(), library_panel()), destinations):
        paste_panel(canvas, panel, destination)
    draw.rounded_rectangle((704, 20, 1344, 86), radius=22, fill="#ffffff", outline="#d7dcda", width=2)
    draw.text((1024, 53), "BrightOS  ·  小纸Pico", anchor="mm", font=text_font(30), fill="#242827")
    output = root / "docs/assets/brightos-system-reference.png"
    output.parent.mkdir(parents=True, exist_ok=True)
    canvas.save(output)
    print(output)


if __name__ == "__main__":
    main()
