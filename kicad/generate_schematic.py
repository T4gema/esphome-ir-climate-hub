# Usage: python3 generate_schematic.py   (rewrites ir-climate-hub.kicad_sch and Project.kicad_sym)
import uuid, os
U=lambda: str(uuid.uuid4())
LIB="/usr/share/kicad/symbols/"
def libsym(lib,name):
    s=open(LIB+lib+".kicad_sym").read()
    i=s.find(f'\n\t(symbol "{name}"'); j=s.find('\n\t(symbol "',i+5)
    if j<0: j=s.rfind(')')
    blk=s[i:j].strip()
    return blk.replace(f'(symbol "{name}"',f'(symbol "{lib}:{name}"',1)

# --- custom symbol: ESP32 DevKit 30-pin ---
L=["EN","VP/GPIO36","VN/GPIO39","GPIO34","GPIO35","GPIO32","GPIO33","GPIO25","GPIO26","GPIO27","GPIO14","GPIO12","GPIO13","GND","VIN"]
R=["GPIO23","GPIO22","TX0/GPIO1","RX0/GPIO3","GPIO21","GPIO19","GPIO18","GPIO5","TX2/GPIO17","RX2/GPIO16","GPIO4","GPIO2","GPIO15","GND","3V3"]
def ptype(n): return {"GND":"power_in","VIN":"power_in","3V3":"power_out"}.get(n,"bidirectional")
pins=[]
for i,n in enumerate(L):
    y=17.78-2.54*i
    pins.append(f'(pin {ptype(n)} line (at -17.78 {y:.2f} 0) (length 5.08) (name "{n}" (effects (font (size 1.27 1.27)))) (number "{i+1}" (effects (font (size 1.27 1.27)))))')
for i,n in enumerate(R):
    y=17.78-2.54*i
    pins.append(f'(pin {ptype(n)} line (at 17.78 {y:.2f} 180) (length 5.08) (name "{n}" (effects (font (size 1.27 1.27)))) (number "{i+16}" (effects (font (size 1.27 1.27)))))')
esp=f'''(symbol "Project:ESP32_DevKit_30" (pin_names (offset 1.016)) (exclude_from_sim no) (in_bom yes) (on_board yes)
 (property "Reference" "U" (at 0 22.86 0) (effects (font (size 1.27 1.27))))
 (property "Value" "ESP32_DevKit_30" (at 0 -22.86 0) (effects (font (size 1.27 1.27))))
 (property "Footprint" "" (at 0 0 0) (effects (font (size 1.27 1.27)) hide))
 (property "Datasheet" "" (at 0 0 0) (effects (font (size 1.27 1.27)) hide))
 (property "Description" "ESP32 DevKit V1 30 pin (ESP32-WROOM-32, CH340)" (at 0 0 0) (effects (font (size 1.27 1.27)) hide))
 (symbol "ESP32_DevKit_30_0_1" (rectangle (start -12.7 20.32) (end 12.7 -20.32) (stroke (width 0.254) (type default)) (fill (type background))))
 (symbol "ESP32_DevKit_30_1_1" {" ".join(pins)}))'''

# --- custom symbol: Tuya IRC02 board, only the points in use ---
T=[("LED_IR (R12)",7.62,"input"),("IR_OUT (receiver)",5.08,"output"),("3V3 (receiver)",-2.54,"power_out"),("CEN (CB3S)",-5.08,"input"),("GND",-7.62,"passive"),("5V",-10.16,"power_out")]
tp=" ".join(f'(pin {t} line (at 20.32 {y:.2f} 180) (length 5.08) (name "{n}" (effects (font (size 1.27 1.27)))) (number "{i+1}" (effects (font (size 1.27 1.27)))))' for i,(n,y,t) in enumerate(T))
tuya=f'''(symbol "Project:Tuya_IRC02" (pin_names (offset 1.016)) (exclude_from_sim no) (in_bom yes) (on_board yes)
 (property "Reference" "A" (at 0 12.7 0) (effects (font (size 1.27 1.27))))
 (property "Value" "Tuya_IRC02" (at 0 -15.24 0) (effects (font (size 1.27 1.27))))
 (property "Footprint" "" (at 0 0 0) (effects (font (size 1.27 1.27)) hide))
 (property "Datasheet" "" (at 0 0 0) (effects (font (size 1.27 1.27)) hide))
 (property "Description" "Tuya IRC02 IR blaster (CB3S module), solder points in use" (at 0 0 0) (effects (font (size 1.27 1.27)) hide))
 (symbol "Tuya_IRC02_0_1" (rectangle (start -15.24 10.16) (end 15.24 -12.7) (stroke (width 0.254) (type default)) (fill (type background))))
 (symbol "Tuya_IRC02_1_1" {tp}))'''
libs=[tuya,esp,libsym("Device","R"),libsym("power","GND"),libsym("power","+5V"),libsym("power","PWR_FLAG"),libsym("power","+3V3"),libsym("Connector_Generic","Conn_01x04")]
ROOT=U(); PROJ="ir-climate-hub"
items=[]
def sym(lib_id,ref,val,x,y,rot=0,npins=1,refpos=None,valpos=None,hide_ref=False,dnp="no"):
    rp=refpos or (x+2.54,y-2.54); vp=valpos or (x+2.54,y+2.54)
    pl=" ".join(f'(pin "{k}" (uuid "{U()}"))' for k in range(1,npins+1))
    hr=" hide" if hide_ref else ""
    items.append(f'''(symbol (lib_id "{lib_id}") (at {x} {y} {rot}) (unit 1) (exclude_from_sim no) (in_bom yes) (on_board yes) (dnp {dnp}) (uuid "{U()}")
 (property "Reference" "{ref}" (at {rp[0]} {rp[1]} 0) (effects (font (size 1.27 1.27)){hr}))
 (property "Value" "{val}" (at {vp[0]} {vp[1]} 0) (effects (font (size 1.27 1.27))))
 (property "Footprint" "" (at {x} {y} 0) (effects (font (size 1.27 1.27)) hide))
 (property "Datasheet" "" (at {x} {y} 0) (effects (font (size 1.27 1.27)) hide))
 {pl}
 (instances (project "{PROJ}" (path "/{ROOT}" (reference "{ref}") (unit 1)))))''')
def wire(*pts):
    for a,b in zip(pts,pts[1:]):
        items.append(f'(wire (pts (xy {a[0]} {a[1]}) (xy {b[0]} {b[1]})) (stroke (width 0) (type default)) (uuid "{U()}"))')
def label(t,x,y,rot=0):
    j='left' if rot==0 else 'right'
    items.append(f'(label "{t}" (at {x} {y} {rot}) (effects (font (size 1.27 1.27)) (justify {j} bottom)) (uuid "{U()}"))')
def nc(x,y): items.append(f'(no_connect (at {x} {y}) (uuid "{U()}"))')
def junction(x,y): items.append(f'(junction (at {x} {y}) (diameter 0) (color 0 0 0 0) (uuid "{U()}"))')
def text(t,x,y,size=1.27): items.append(f'(text "{t}" (exclude_from_sim no) (at {x} {y} 0) (effects (font (size {size} {size})) (justify left)) (uuid "{U()}"))')
pw=[0]
def power(kind,x,y,rot=0):
    pw[0]+=1; ref=("#FLG" if kind=="PWR_FLAG" else "#PWR")+f"{pw[0]:02d}"
    sym(f"power:{kind}",ref,kind,x,y,rot,1,hide_ref=True,valpos=(x,y+(3.81 if (kind=="GND")^(rot==180) else -3.81)))


# ESP32
EX,EY=147.32,101.6
sym("Project:ESP32_DevKit_30","U1","ESP32 DevKit 30-pin",EX,EY,0,30,refpos=(EX,EY-22.86),valpos=(EX,EY+22.86))
lp=lambda i:(round(EX-17.78,2),round(EY-(17.78-2.54*i),2))
rp=lambda i:(round(EX+17.78,2),round(EY-(17.78-2.54*i),2))
for i in range(15):
    if i not in (7,8,13,14): nc(*lp(i))
    if i not in (1,4,13,14): nc(*rp(i))
# Tuya: every wire is horizontal up to the ESP32
TX,TY=58.42,109.22
sym("Project:Tuya_IRC02","A1","Tuya IRC02 (CB3S off)",TX,TY,0,6,refpos=(TX,TY-12.7),valpos=(TX,TY+15.24))
t=lambda i:(round(TX+20.32,2),round(TY-T[i][1],2))
wire(t(0),lp(7)); label("IR_TX",104.14,lp(7)[1])
R=(91.44,t(1)[1]); wire(t(1),R,lp(8)); junction(*R); label("IR_RX",104.14,lp(8)[1])
sym("Device:R","R1","1.44k",91.44,107.95,0,2,refpos=(93.98,106.68),valpos=(93.98,109.22))
wire(t(2),(91.44,t(2)[1]))
C=(83.82,t(4)[1]); G=(104.14,t(4)[1]); F=(114.3,t(4)[1])
wire(t(3),(83.82,t(3)[1]),C); wire(t(4),C,G,F,lp(13)); junction(*C); junction(*G); junction(*F)
wire(G,(104.14,127.0)); power("GND",104.14,127.0); power("PWR_FLAG",*F)
V=(121.92,t(5)[1]); wire(t(5),V,lp(14)); junction(*V); wire(V,(121.92,127.0)); power("+5V",121.92,127.0,180)
# sensor side
wire(rp(1),(175.26,rp(1)[1])); label("SCL",175.26,rp(1)[1])
wire(rp(4),(175.26,rp(4)[1])); label("SDA",175.26,rp(4)[1])
wire(rp(13),(175.26,rp(13)[1]),(175.26,127.0)); power("GND",175.26,127.0)
wire(rp(14),(167.64,rp(14)[1]),(167.64,127.0)); power("+3V3",167.64,127.0,180)
def i2c_conn(ref,val,X,Y,dnp="no"):
    sym("Connector_Generic:Conn_01x04",ref,val,X,Y,0,4,refpos=(X,Y-5.08),valpos=(X+20.32,Y+1.27),dnp=dnp)
    px=round(X-5.08,2); l=px-12.7
    wire((px,Y-2.54),(px-15.24,Y-2.54)); power("+3V3",px-15.24,Y-2.54)
    wire((px,Y),(px-20.32,Y),(px-20.32,Y+7.62)); power("GND",px-20.32,Y+7.62)
    wire((px,Y+2.54),(l,Y+2.54)); label("SCL",l,Y+2.54)
    wire((px,Y+5.08),(l,Y+5.08)); label("SDA",l,Y+5.08)
i2c_conn("J1","SHT41 (temp/humidity, 0x44)",238.76,83.82)
i2c_conn("J2","SGP40/SGP41 (VOC, 0x59)",238.76,109.22,"yes")
text("J1, J2: 1 = VCC 3.3 V   2 = GND   3 = SCL   4 = SDA\\nPin order differs between breakouts: follow the silkscreen.\\nJ2 is optional. I2C pull-ups are on the breakouts.",205.74,129.54)
text("GPIO16 is reserved for a VINDRIKTNING (not connected).",205.74,139.7)
text("Power: a single cable, into the Tuya micro-USB (5 V 2 A).\\nNEVER plug in the ESP32 USB at the same time.",38.1,144.78)
text("R1 is soldered on the Tuya, between signal and 3.3 V of the receiver: the powered-off CB3S pulls the signal down.\\nCEN to GND keeps the CB3S off: the jumper is on the Tuya. LED_IR = lower side of R12.\\nDo NOT join the 3.3 V of the Tuya and of the ESP32.",38.1,157.48)
text("ESPHome IR climate hub - wiring diagram",38.1,50.8,2.54)

sch=f'''(kicad_sch (version 20231120) (generator "eeschema") (generator_version "8.0") (uuid "{ROOT}") (paper "A4")
 (title_block (title "ESPHome IR climate hub") (date "2026-12-19") (rev "1") (comment 1 "ESP32 DevKit 30-pin + SHT41 + IR hardware of a Tuya IRC02"))
 (lib_symbols {chr(10).join(libs)})
 {chr(10).join(items)}
 (sheet_instances (path "/" (page "1"))))
'''
D=os.path.dirname(os.path.abspath(__file__))
open(D+"/ir-climate-hub.kicad_sch","w").write(sch)
open(D+"/Project.kicad_sym","w").write('(kicad_symbol_lib (version 20231120) (generator "kicad_symbol_editor") (generator_version "8.0")\n'+"\n".join(x.replace("Project:","",1) for x in (esp,tuya))+")\n")
