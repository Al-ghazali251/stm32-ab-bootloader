# Draws the two background pictures for the Nextion screen (NX8048P070, 800x480).
# Run: python gen_art.py   (needs Pillow and the DejaVu fonts)
# Writes bg_lite.png (page 0), bg_memory_lite.png (page 1) and two preview images.
from PIL import Image, ImageDraw, ImageFont
W,H=800,480
BG=(11,18,32); PANEL=(22,34,56); EDGE=(48,70,110); HEAD=(16,28,52); TRACK=(8,13,24)
TXT=(230,236,246); DIM=(130,146,172); GREEN=(46,204,113); AMBER=(245,166,35); RED=(231,76,60); BLUE=(52,152,219); DARK=(10,16,28)
D="/usr/share/fonts/truetype/dejavu/DejaVuSans%s.ttf"
def f(sz,b=False): return ImageFont.truetype(D%("-Bold" if b else ""),sz)
def ctr(d,box,t,font,fill): d.text(((box[0]+box[2])/2,(box[1]+box[3])/2),t,font=font,fill=fill,anchor="mm")
def draw(sample):
    im=Image.new("RGB",(W,H),BG); d=ImageDraw.Draw(im)
    d.rectangle([0,0,W,56],fill=HEAD); d.line([0,56,W,56],fill=EDGE,width=2)
    d.text((24,28),"A/B BOOTLOADER",font=f(26,True),fill=TXT,anchor="lm")
    d.rounded_rectangle((440,12,580,44),16,fill=BLUE); ctr(d,(440,12,580,44),"MEMORY",f(18,True),DARK)
    for x,n in ((24,"SLOT A"),(408,"SLOT B")):
        d.rounded_rectangle([x,76,x+368,236],14,fill=PANEL,outline=EDGE,width=2)
        d.text((x+24,102),n,font=f(20,True),fill=DIM,anchor="lm")
    d.rounded_rectangle([24,252,776,308],12,fill=PANEL,outline=EDGE,width=2)
    d.text((24,326),"UPDATE",font=f(14,True),fill=DIM,anchor="lm")
    d.rounded_rectangle([24,340,776,366],12,fill=TRACK,outline=EDGE,width=2)
    for x,c,t in ((24,BLUE,"ARM TRIAL"),(280,AMBER,"SWITCH"),(536,RED,"RESET")):
        d.rounded_rectangle([x,388,x+240,456],16,fill=c); ctr(d,(x,388,x+240,456),t,f(24,True),DARK)
    if sample:
        p=(600,12,776,44); d.rounded_rectangle(p,16,fill=AMBER); ctr(d,p,"TRIAL B",f(20,True),DARK)
        d.text((48,170),"v13",font=f(56,True),fill=TXT,anchor="lm"); d.text((432,170),"v13",font=f(56,True),fill=TXT,anchor="lm")
        d.text((44,280),"Running: B   Trials left: 2",font=f(24,True),fill=TXT,anchor="lm")
        d.rounded_rectangle([26,342,26+int(748*.6),364],10,fill=GREEN)
    return im
draw(False).save("bg_lite.png"); draw(True).save("preview_status_page.png")

# ---- memory page (page1) ----
ROWS=[("BOOTLOADER",32.0,3.8,AMBER),("SLOT A",128.0,6.0,GREEN),("SLOT B",128.0,6.0,GREEN),("RAM",128.0,1.7,BLUE)]   # sample values for the preview only
def mem(sample):
    im=Image.new("RGB",(W,H),BG); d=ImageDraw.Draw(im)
    d.rectangle([0,0,W,56],fill=HEAD); d.line([0,56,W,56],fill=EDGE,width=2)
    d.text((24,28),"MEMORY",font=f(26,True),fill=TXT,anchor="lm")
    d.rounded_rectangle((640,12,776,44),16,fill=BLUE); ctr(d,(640,12,776,44),"BACK",f(18,True),DARK)
    for i,(n,tot,used,col) in enumerate(ROWS):
        y=84+i*96
        d.text((40,y+10),n,font=f(20,True),fill=DIM,anchor="lm")
        d.rounded_rectangle([40,y+34,760,y+62],12,fill=TRACK,outline=EDGE,width=2)
        if sample:
            d.text((760,y+10),f"{used:.1f} / {tot:.1f} KB",font=f(24,True),fill=TXT,anchor="rm")
            d.rounded_rectangle([42,y+36,42+int(716*used/tot),y+60],10,fill=col)
    return im
mem(False).save("bg_memory_lite.png"); mem(True).save("preview_memory_page.png")
