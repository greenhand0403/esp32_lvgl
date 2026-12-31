"""Convert the supplied Snap! v701 project to ESP32 flash data. Python 3.11 + Pillow."""
import base64
import io
import struct
import sys
import wave
import xml.etree.ElementTree as ET
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
tree = ET.parse(sys.argv[1])
actors = [tree.find('.//stage'), *tree.iter('sprite')]
font_path = sys.argv[2] if len(sys.argv) > 2 else 'C:/Windows/Fonts/msyhbd.ttc'
blob = bytearray()
frames = {}
names = []
header = ['#pragma once', 'namespace art {']


def read(actor, number, scale=.5):
    node = actors[actor].findall('./costumes//costume')[number-1]
    image = Image.open(io.BytesIO(base64.b64decode(node.get('image').split(',')[1])))
    return image.convert('RGBA').resize(tuple(round(v*scale) for v in image.size),
                                        Image.Resampling.LANCZOS)


def rgb565(r, g, b):
    return (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)


for n in (1, 2):
    bg = read(0, n)
    assert bg.size == (240, 180)
    for r, g, b, _ in bg.get_flattened_data():
        blob.extend(struct.pack('<H', rgb565(r, g, b)))


def add(group, n, image):
    # Offsets relative to costume centre. Each scanline stores only visible runs.
    w, h = image.size
    box = image.getchannel('A').point(lambda a: 255 if a >= 12 else 0).getbbox()
    if not box:
        return
    sub = image.crop(box).quantize(192, Image.Quantize.FASTOCTREE)
    rgba = sub.convert('RGBA')
    start = len(blob)
    frames[group, n] = start
    palette = {}
    rows = bytearray()
    for y in range(sub.height):
        x = 0
        while x < sub.width:
            if rgba.getpixel((x,y))[3] < 12:
                x += 1
                continue
            left = x
            pixels = bytearray()
            while x < sub.width and rgba.getpixel((x,y))[3] >= 12:
                color = rgba.getpixel((x,y))
                pixels.append(palette.setdefault(color, len(palette)))
                x += 1
            rows.extend((left, len(pixels)))
            rows.extend(pixels)
        rows.append(255)
    blob.extend(struct.pack('<bbBB', box[0]-w//2, box[1]-h//2, sub.height, len(palette)))
    for r, g, b, a in palette:
        blob.extend(struct.pack('<HB', rgb565(r, g, b), a))
    blob.extend(rows)


def group(name, actor, numbers, scale=.5):
    for n in numbers:
        add(name, n, read(actor, n, scale))
    offsets = [str(frames.get((name, n), 0)) for n in range(max(numbers)+1)]
    header.append('constexpr unsigned %s[] = {%s};' % (name, ','.join(offsets)))


group('dancer', 1, [1, *[11*d+i for d in range(4) for i in (4,6,7,8,9,10,11,12)],
                   *range(68,84)])
group('king', 2, [1, *range(25,33), *range(36,44), *range(47,55), *range(58,66),
                 *range(94,110)], .215)
group('solo', 2, [1, *range(24,28), *range(35,39), *range(68,72), *range(79,83),
                 *range(90,94), *range(110,138)])
group('hazard', 9, range(1,25))
group('knots', 10, range(1,36))
group('fire', 3, range(1,9), .42)
for n in range(1,5):
    add('keys', n, read(n+3, 2, .5))
header.append('constexpr unsigned arrow[] = {0,' +
              ','.join(str(frames['keys', n]) for n in range(1,5)) + '};')


def label(name, text, size, color):
    font = ImageFont.truetype(font_path, size)
    left, top, right, bottom = font.getbbox(text)
    image = Image.new('RGBA', (right-left+2, bottom-top+2))
    ImageDraw.Draw(image).text((1-left,1-top), text, fill=color, font=font)
    add(name, 0, image)
    header.append('constexpr unsigned %s = %d;' % (name, frames[name, 0]))


ivory, gold, red, blue = '#fff4da', '#ffcf72', '#ff826e', '#73dfea'
label('title', '红绳独舞', 19, gold)
label('score', 'PERFECT', 11, gold)
label('start', '短按开始', 17, ivory)
label('practice', '长按松开  ·  练习独舞', 12, blue)
label('controls', '左旋 ←    右旋 →    松开跳 ↑    按下蹲 ↓', 12, ivory)
label('round1', '同向跟跳', 16, gold)
label('round2', '反向救援', 16, red)
label('round3', '法老独舞', 16, blue)
label('ready1', '绳火到手时  同向出招', 14, ivory)
label('ready2', '绳火到手时  反向出招', 14, ivory)
label('ready3', '看法老  膝开跳  膝合蹲', 14, ivory)
label('pressed', '松开 ↑', 13, blue)
label('perfect', 'PERFECT', 17, gold)
label('good', 'GOOD', 17, blue)
label('miss', 'MISS', 17, red)
label('fail', '挑战失败', 20, red)
label('win', '完美谢幕', 20, gold)
label('clear', '挑战成功', 20, gold)
label('done', '练习完成', 20, blue)
label('retry', '短按重玩    长按返回', 14, ivory)
label('training', '独舞练习', 16, blue)
for i, c in enumerate('0123456789/+-'):
    label('digit'+str(i), c, 16, ivory)
header.append('constexpr unsigned digits[] = {' +
              ','.join('digit'+str(i) for i in range(13)) + '};')
(ROOT/'assets/graphics.bin').write_bytes(blob)
print('Graphics:',len(blob))

pcm = bytearray()
for sound, rate in zip(tree.iter('sound'), (44100,22050,22050), strict=True):
    with wave.open(io.BytesIO(base64.b64decode(sound.get('sound').split(',')[1]))) as wav:
        assert (wav.getnchannels(), wav.getsampwidth(), wav.getframerate()) == (1,2,rate)
        samples = [s for s, in struct.iter_unpack('<h', wav.readframes(wav.getnframes()))]
    if rate == 44100:
        samples = [(a+b)//2 for a,b in zip(samples[::2], samples[1::2])]
        assert len(samples) == 60*22050
    pcm.extend((s+32768)>>8 for s in samples)
    print(sound.get('name'),len(samples))
    names.append(str(len(pcm)))
header.append('constexpr unsigned audioEnd[] = {' + ','.join(names) + '};')
(ROOT/'assets/audio.bin').write_bytes(pcm)
chart = next(x.text[1:] for x in tree.iter('l') if (x.text or '').startswith('舞1324'))
assert len(chart) == 61 and set(chart) == set("1234")
header.append('constexpr char chart[] = "'+chart+'";')
(ROOT/'include/Assets.h').write_text('\n'.join(header+['}', '']),encoding='utf8')
