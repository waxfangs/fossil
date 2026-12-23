# Makes fonts.h: letters as small pictures (all under the Open Font License, see licenses/).
# LIFT is set in DM Sans, SLICE in Archivo Black, PIECES in Montserrat; three sizes each: headline, buttons, small.
import sys
from PIL import Image, ImageDraw, ImageFont
G="/usr/share/fonts/truetype/google-fonts/ofl/"
D,A,M=G+"dmsans/DMSans[opsz,wght].ttf",G+"archivoblack/ArchivoBlack-Regular.ttf",G+"montserrat/Montserrat[wght].ttf"
F=[("L_BIG",D,46,(14,800)),("L_MID",D,33,(14,700)),("L_LOW",D,26,(14,500)),
   ("S_BIG",A,40,None),("S_MID",A,28,None),("S_LOW",D,26,(14,600)),
   ("P_BIG",M,40,(900,)),("P_MID",M,29,(800,)),("P_LOW",M,24,(600,))]
out=["/* made by tools/makefonts.py from DM Sans, Archivo Black and Montserrat (Open Font License, see licenses/) */",
"typedef struct { unsigned short w; short ox; unsigned short adv; unsigned int at; } Glyph;",
"typedef struct { int h, base; const Glyph *g; const unsigned char *px; } Font;","enum { "+", ".join("F_"+f[0] for f in F)+", F_COUNT };"]
hs=[]
for n,p,s,ax in F:
    f=ImageFont.truetype(p,s)
    if ax: f.set_variation_by_axes(list(ax))
    asc,desc=f.getmetrics(); h=asc+desc; px=bytearray(); gl=[]
    for i in range(32,127):
        c=chr(i); x0,_,x1,_=f.getbbox(c); x0=min(0,x0)-1; w=max(1,x1-x0+2)
        im=Image.new("L",(int(w),h),0); ImageDraw.Draw(im).text((-x0,0),c,font=f,fill=255)
        gl.append((int(w),int(x0),round(f.getlength(c)),len(px))); px+=im.tobytes()
    out.append("static const Glyph %s_G[95]={%s};"%(n,",".join("{%d,%d,%d,%d}"%g for g in gl)))
    out.append("static const unsigned char %s_P[%d]={"%(n,len(px)))
    for i in range(0,len(px),64): out.append(",".join(map(str,px[i:i+64]))+",")
    out.append("};"); hs.append((n,h,asc))
out.append("static const Font FONTS[F_COUNT]={"+",".join("{%d,%d,%s_G,%s_P}"%(h,a,n,n) for n,h,a in hs)+"};")
open("fonts.h","w").write("\n".join(out)+"\n")
