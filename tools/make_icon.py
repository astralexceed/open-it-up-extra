# The icon of Open It UP EXTRA: "EX" in white blocks on plain blue (0, 1, 157); the launchers'
# "It UP" is a lighter blue (129, 182, 249), to read on their dark background. Own artwork.
# Run from assets/icons: python3 ../../tools/make_icon.py
import struct, io
from PIL import Image, ImageDraw
BLUE = (0, 1, 157)
WHITE = (255, 255, 255)
# "E" de 250 x 480 con trazo de 100, y "X" de 300 x 480 en bloques de 100 x 96.
E = [(190,260,100,480),(190,260,250,100),(190,450,200,100),(190,640,250,100)]
X = [(510,260,100,96),(710,260,100,96),(560,356,100,96),(660,356,100,96),(610,452,100,96),
     (560,548,100,96),(660,548,100,96),(510,644,100,96),(710,644,100,96)]
LETTERS = E + X
def hexc(c): return '#%02x%02x%02x' % c
def svg():
    rects = ''.join('<rect x="%d" y="%d" width="%d" height="%d" fill="%s"/>' % (x, y, w, h, hexc(WHITE)) for x,y,w,h in LETTERS)
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1000 1000">'
            '<rect width="1000" height="1000" rx="140" fill="%s"/>' % hexc(BLUE) + rects + '</svg>')
def render(size):
    s = 4; big = size * s; k = big / 1000
    im = Image.new('RGBA', (big, big), (0,0,0,0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((0,0,big-1,big-1), radius=int(140*k), fill=BLUE + (255,))
    for x,y,w,h in LETTERS:
        d.rectangle((x*k, y*k, (x+w)*k-1, (y+h)*k-1), fill=WHITE)
    return im.resize((size,size), Image.LANCZOS)
def png(size):
    b = io.BytesIO(); render(size).save(b, 'PNG'); return b.getvalue()
open('icon.svg','w').write(svg())
render(1024).save('icon.png')
# .ico con PNG dentro, 6 tamanos
sizes = [16,32,48,64,128,256]; data = [png(z) for z in sizes]
out = struct.pack('<HHH',0,1,len(sizes)); off = 6 + 16*len(sizes)
for z,b in zip(sizes,data):
    out += struct.pack('<BBBBHHII', z%256, z%256, 0, 0, 1, 32, len(b), off); off += len(b)
open('icon.ico','wb').write(out + b''.join(data))
# .icns con PNG dentro
ents = [(b'icp4',16),(b'icp5',32),(b'icp6',64),(b'ic07',128),(b'ic08',256),(b'ic09',512),(b'ic10',1024),
        (b'ic11',32),(b'ic12',64),(b'ic13',256),(b'ic14',512)]
body = b''.join(t + struct.pack('>I', 8+len(p)) + p for t,p in ((t,png(z)) for t,z in ents))
open('icon.icns','wb').write(b'icns' + struct.pack('>I', 8+len(body)) + body)
print(svg())
