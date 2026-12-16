"""Hand-laid wiring schematic for the XC70 live-data dongle -> wiring.svg (+ png preview)."""
RED='#d6281e'; BLK='#222'; YEL='#c99a06'; GRN='#2e8b3a'; BLU='#2b6cb0'; ORG='#e07b39'; PUR='#7b4bb8'
o=[]
def line(pts,c,w=2.2): o.append(f'<polyline points="{" ".join(f"{x},{y}" for x,y in pts)}" fill="none" stroke="{c}" stroke-width="{w}" stroke-linejoin="round" stroke-linecap="round"/>')
def hop(y,x1,x2,hops,c,w=2.2):
    d=f'M{x1},{y}'
    for hx in sorted(hops): d+=f' L{hx-6},{y} A6,6 0 0 1 {hx+6},{y}'
    d+=f' L{x2},{y}'
    o.append(f'<path d="{d}" fill="none" stroke="{c}" stroke-width="{w}"/>')
def dot(x,y,c): o.append(f'<circle cx="{x}" cy="{y}" r="4" fill="{c}"/>')
def txt(x,y,s,size=13,anchor='start',c='#222',weight='normal',italic=False):
    o.append(f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{anchor}" fill="{c}" font-weight="{weight}"{" font-style=\"italic\"" if italic else ""}>{s}</text>')
def box(x,y,w,h,title,sub,fill):
    o.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="6" fill="{fill}" stroke="#333" stroke-width="1.6"/>')
    txt(x+w/2,y-22,title,14,'middle',weight='bold'); txt(x+w/2,y-7,sub,11,'middle',c='#555')
def pin(x,y,side,num,name,c):
    """pin stub on a box edge; returns the outer end point"""
    L=22
    if side=='r': line([(x,y),(x+L,y)],c); txt(x-6,y+4,name,12,'end'); txt(x+3,y-4,num,10,c='#666'); return (x+L,y)
    if side=='l': line([(x,y),(x-L,y)],c); txt(x+6,y+4,name,12); txt(x-3,y-4,num,10,'end',c='#666'); return (x-L,y)
    if side=='b': line([(x,y),(x,y+L)],c); txt(x,y-6,name,11,'middle'); txt(x+4,y+14,num,10,c='#666'); return (x,y+L)
    if side=='t': line([(x,y),(x,y-L)],c); txt(x,y+15,name,11,'middle'); txt(x+4,y-12,num,10,c='#666'); return (x,y-L)
def gnd(x,y,drop=14):
    line([(x,y),(x,y+drop)],BLK); y+=drop
    for i,w in enumerate((14,9,4)): line([(x-w,y+i*5),(x+w,y+i*5)],BLK,2)

# ---------- J1 OBD2 plug ----------
box(40,80,170,140,'J1  OBD2 plug','J1962 male, into the car','#ece7e1')
j1v=pin(210,110,'r','16','+12 V batt',RED); j1h=pin(210,150,'r','6','CAN-H',YEL); j1l=pin(210,185,'r','14','CAN-L',GRN)
g=pin(85,220,'b','4','GND',BLK); gnd(*g); txt(70,276,'chassis',10,'middle',c='#666')
g=pin(160,220,'b','5','GND',BLK); gnd(*g); txt(175,276,'signal',10,'middle',c='#666')

# ---------- J2 4-pin header ----------
box(40,340,170,140,'J2  4-pin 5.08 header','panel mount, side wall','#dcefdc')
j2l=pin(210,370,'r','4','CAN-L',GRN); j2h=pin(210,400,'r','3','CAN-H',YEL); j2v=pin(210,435,'r','1','+12 V',RED)
g=pin(125,480,'b','2','GND',BLK); gnd(*g)
txt(125,545,'J2 is in parallel with J1: same 4 nets',10,'middle',c='#666',italic=True)
txt(125,560,'(the 2 A fuse is in the external J2 harness)',10,'middle',c='#666',italic=True)

# ---------- parallel buses (nested so nothing crosses) ----------
xV,xH,xL=330,300,270
line([j1v,(xV,110)],RED); hop(435,j2v[0],xV,[xL,xH],RED); line([(xV,435),(xV,110)],RED); dot(xV,110,RED)
yH,yL=500,525
line([j1h,(xH,150),(xH,yH)],YEL); hop(400,j2h[0],xH,[xL],YEL); dot(xH,400,YEL)
line([j1l,(xL,185),(xL,yL)],GRN); line([j2l,(xL,370)],GRN); dot(xL,370,GRN)

# ---------- fuse + TVS ----------
line([(xV,110),(435,110)],RED)
line([(435,110),(560,110)],RED); dot(480,110,RED)
# TVS (cathode up) across the buck input
line([(480,110),(480,150)],RED)
o.append(f'<polygon points="470,170 490,170 480,152" fill="#fff" stroke="{RED}" stroke-width="2"/>')
line([(468,150),(492,150)],RED,2); line([(468,150),(464,145)],RED,2); line([(492,150),(496,155)],RED,2)
line([(480,170),(480,182)],BLK); gnd(480,182,6)
txt(496,168,'D1  TVS SMBJ18A',10,c=RED); txt(496,181,'clamps spikes',10,c=RED)

# ---------- U1 buck ----------
box(582,80,150,90,'U1  5 V buck','12 V in → 5 V out','#dcebd5')
pin(582,110,'l','','IN+',RED)
u1o=pin(732,110,'r','','OUT+',ORG)
g=pin(657,170,'b','','GND',BLK); gnd(*g)

# ---------- U3 ESP32 ----------
box(880,80,180,480,'U3  ESP32','30-pin dev board','#fbe5d4')
u3v=pin(880,110,'l','','VIN (5 V)',ORG)
u3_33=pin(880,300,'l','','3V3',PUR)
u3tx=pin(880,yH,'l','','GPIO21  TWAI TX',BLU)
u3rx=pin(880,yL,'l','','GPIO22  TWAI RX',BLU)
g=pin(970,560,'b','','GND',BLK); gnd(*g)
line([(1060,200),(1076,200)],'#666',2); txt(1082,204,'USB-C to PC',10,c='#666')
line([u1o,u3v],ORG); txt(805,103,'+5 V',12,'middle',c=ORG,weight='bold')

# ---------- U2 SN65HVD230 ----------
box(560,465,170,95,'','','#dbe7f6'); txt(680,580,'U2  SN65HVD230',14,'middle',weight='bold'); txt(680,595,'3.3 V CAN transceiver',11,'middle',c='#555')
u2h=pin(560,yH,'l','','CANH',YEL); u2l=pin(560,yL,'l','','CANL',GRN)
u2d=pin(730,yH,'r','','D (CTX)',BLU); u2r=pin(730,yL,'r','','R (CRX)',BLU)
u2p=pin(645,465,'t','','3V3',PUR)
g=pin(590,560,'b','','GND',BLK); gnd(*g)
line([(xH,yH),u2h],YEL); line([(xL,yL),u2l],GRN)
line([u3_33,(645,300),u2p],PUR); txt(760,293,'3V3',12,'middle',c=PUR,weight='bold')
line([u2d,u3tx],BLU); line([u2r,u3rx],BLU)
txt(404,yH-6,'CAN-H',11,'middle',c=YEL,weight='bold'); txt(404,yL+16,'CAN-L',11,'middle',c=GRN,weight='bold')
txt(530,103,'+12 V',11,'middle',c=RED,weight='bold')

# ---------- notes ----------
y0=650
gnd(52,y0-8,0); txt(72,y0+2,'Common ground. Every ground symbol is the same net: OBD2 pins 4 and 5, header pin 2, buck GND, SN65HVD230 GND, ESP32 GND and the TVS.',12,weight='bold')
txt(40,y0+26,'• Buck 5 V goes to the ESP32 VIN/5V pin, never to 3V3.   • SN65HVD230 runs from the ESP32 3V3 pin.   • HS-CAN, 500 kbps (OBD2 pins 6 and 14).',12)
txt(40,y0+46,'• Remove the transceiver board’s 120 Ω terminator if fitted: the car’s bus is already terminated.   • Stranded 22–24 AWG; header pins trimmed to ~3 mm and heat-shrunk.',12)

W,H=1160,710
svg=(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" font-family="Inter,Segoe UI,Helvetica,Arial,sans-serif">'
     f'<rect width="{W}" height="{H}" fill="#fff"/>'+''.join(o)+'</svg>')
import os; HERE=os.path.dirname(os.path.abspath(__file__))
open(os.path.join(HERE,'wiring.svg'),'w').write(svg)
import cairosvg; cairosvg.svg2png(bytestring=svg.encode(),write_to=os.path.join(HERE,'wiring.png'),output_width=1665)
print('ok')
