from pathlib import Path
import struct, io
from PIL import Image
import cairosvg
base=Path(__file__).resolve().parent
for color in ['a','b','cw','cb','gw','gb']:
    for piece in 'PNBRQK':
        name=('w' if color=='a' else color)+piece
        raster=Image.open(io.BytesIO(cairosvg.svg2png(url=str(base/(name+'.svg')),output_width=96,output_height=96))).convert('RGBA')
        raster.save(base.parent/'android/assets/pieces'/f'{name}.png',optimize=True)
        pix=b''.join(bytes((b*a//255,g*a//255,r*a//255,a)) for r,g,b,a in raster.getdata())
        # Positive height with rows ordered bottom to top.
        pix=b''.join(pix[i*384:(i+1)*384] for i in range(95,-1,-1))
        (base.parent/'windows'/f'{name}.bmp').write_bytes(struct.pack('<2sIHHI',b'BM',54+len(pix),0,0,54)+struct.pack('<IiiHHIIiiII',40,96,96,1,32,0,len(pix),0,0,0,0)+pix)
