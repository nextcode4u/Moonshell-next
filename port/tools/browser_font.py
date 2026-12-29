"""Generate the small fallback browser alphabet from DejaVu Sans."""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

font = ImageFont.truetype(sys.argv[1], 11)
path = Path(__file__).resolve().parents[1] / 'source/browser_font.inc'
with path.open('w') as out:
    print('// DejaVu Sans. See port/languages/licenses/DejaVu.txt.', file=out)
    print('static const unsigned short alphabet[95][13] = {', file=out)
    for n in range(32, 127):
        image = Image.new('L', (16, 12))
        ImageDraw.Draw(image).text((0, 9), chr(n), font=font, fill=255, anchor='ls')
        rows = [sum((image.getpixel((x,y)) >= 104) << x for x in range(16)) for y in range(12)]
        print('    {' + ', '.join(map(str,[round(font.getlength(chr(n)))]+rows)) + '},', file=out)
    print('};', file=out)
