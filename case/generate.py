"""Writes case.json for SolidCraft. Y- = front, Y+ = rear, Z = up. Sizes in mm.

Every size worth tuning is in the PAR table and becomes a parameter of the model.
  python3 generate.py                                   values from the table
  python3 generate.py tuya_holes_cc=41.8 usb_hole_w=12   try other values without editing
  solidcraft-cli run case.json --save case.sc
The same parameters can also be changed inside SolidCraft, by opening case.sc.
"""
import json,math,sys
C=[]
def a(c,**p): C.append({"command":c,"params":p})
PAR=dict(
    # case
    S=70,               # outer side
    H=85,               # outer height
    wall=2,             # walls and roof
    R=8,                # corner radius
    roof_chamfer=2,
    lift=2.5,         # the body extends below the base, so the screw heads (max 2 mm) clear the furniture
    gap=0.3,          # between frame and body, per side
    base_t=2.4, back=2.4, shelf=2,   # frame thicknesses
    z_div=22,           # height of the divider (sensors below, ESP32 above)
    z_tuya=55,          # height of the Tuya shelf
    # Tuya board
    tuya_d=59, tuya_below=10,           # diameter; space below the board
    tuya_holes_cc=41.55, # centre to centre of the two screw holes
    tuya_holes_offset=2, # how much further back one hole is
    tuya_holes_x=0.6, tuya_holes_y=15.9,  # midpoint between the two holes
    tuya_foot_x=-8, tuya_foot_y=-25.5,    # plain support foot, no screw
    tuya_foot_d=5,       # foot diameter
    # M2x10 screws and M2 nuts
    screw_hole=2.4, nut=4.0, nut_gap=0.3,   # nut size across flats
    nut_slot_h=1.9,      # height of the closing nut slots
    nut_depth=6.2,      # from the underside of the Tuya board to the nut face
    col_inset=5.5, col_d=7,           # closing columns: distance from the edge, diameter
    # USB opening and inserts (s = small, m = medium, l = large)
    usb_hole_w=13, usb_hole_h=9, usb_hole_drop=1.5,  # hole centre below the board
    ins_gap=0.25, ins_rim=2.5, ins_flange=1, ins_depth=2.2,
    ins_s_w=9.5, ins_s_h=5.5, ins_m_w=10.5, ins_m_h=6.5, ins_l_w=11.5, ins_l_h=7.5,
    # ESP32 and sensors
    esp_len=51.5, esp_w=28.3, esp_y=-8, esp_post_x=23.3, esp_post_w=3.6,
    sens_w=25.4, sens_h=17.8, sens_x=14, sens_y=-21, sens_post=20, sens_post_w=3,
    # slots and dots
    slot=2.4, slot_w=40, pitch=5, slot_z_air=7.5,
    # infrared grilles on the roof edge: front, right, left and (roof only) rear
    grille_w=4.4,          # width of the cuts (pitch = dots_pitch)
    grille_inner=15.5,       # where the 5 central cuts start on the roof, from the centre
    grille_outer=22,         # where the 2 outer cuts start: further out, or the corners fall off
    grille_z=66,           # how far down the sides they go
    grille_rear=29,       # where they end at the rear, roof only
    dots_d=3, dots_pitch=6, vent_w=30, vent_z=8.2, vent_esp_z=35.2,
)
for x in sys.argv[1:]:
    n,v=x.split("="); assert n in PAR,f"unknown parameter: {n}"; PAR[n]=float(v)
for n,v in PAR.items(): a("parameters.add",name=n,expression=f"{v} mm")
def val(e): return eval(str(e),{"sqrt":math.sqrt},PAR)   # current value, used to pick edges
def box(name,x,y,z,op,tgt=None,body=None):
    """x,y,z = (min,max) numbers or expressions"""
    d=lambda t:f"({t[1]})-({t[0]})"
    p=dict(length=d(x),width=d(y),height=d(z),corner=[str(x[0]),str(y[0]),str(z[0])],operation=op,name=name)
    if tgt: p["targets"]=[tgt]
    if body: p["body_name"]=body
    a("solid.box",**p)
def cyl(name,x,y,z0,z1,d,op,tgt=None,body=None):
    p=dict(diameter=str(d),height=f"({z1})-({z0})",base=[str(x),str(y),str(z0)],operation=op,name=name)
    if tgt: p["targets"]=[tgt]
    if body: p["body_name"]=body
    a("solid.cylinder",**p)
def rows(feats,n,d=(0,0,1)):
    a("solid.pattern.rectangular",features=feats,dir1=list(d),count1=n,spacing1="pitch",name="Rows "+feats[0])
# --- BODY: infrared grilles at the top, 3 air slots at the bottom front (sensors), dotted roof ---
box("Shell block",("-S/2","S/2"),("-S/2","S/2"),("-lift","H"),"new",body="Body")
a("solid.fillet",edges=[[i*val("S/2"),j*val("S/2"),val("H/2")] for i in(1,-1) for j in(1,-1)],radius="R",name="Corners")
a("solid.chamfer",edges=[[0,-val("S/2"),PAR["H"]]],distance="roof_chamfer",name="Top edge")  # 45 degrees: the roof is printed on the plate
a("solid.shell",faces=[[0,0,-PAR["lift"]]],thickness="wall",name="Hollow")
V="(S/2-col_inset)"
for i,n in((-1,"left"),(1,"right")):
    cyl(f"Column {n}",f"{i}*{V}",f"-{V}","base_t+0.2","H-1","col_d","join","Body")
    cyl(f"Screw hole {n}",f"{i}*{V}",f"-{V}","base_t-1",14,"screw_hole","cut","Body")
    box(f"Nut {n}",(f"{i}*{V}-(nut+0.2)/2",f"{i}*{V}+(nut+0.2)/2"),(f"-{V}-2.15",f"-{V}+4.5"),("base_t+3.8","base_t+3.8+nut_slot_h"),"cut","Body")
box("Rear window",("-(S/2-13)","S/2-13"),("S/2-wall-1","S/2+1"),("-lift-1","H-5"),"cut","Body")
L="slot_w/2"
def slot_box(n,x,y,z): box(n,x,y,(f"{z}-slot/2",f"{z}+slot/2"),"cut","Body")
# Cuts parallel to the LED beam, which points upwards: from the roof down the side.
# Printed upside down they need no supports: the only bridge is as wide as one cut.
for side,axis,v in(("front",1,-1),("rear",1,1),("left",0,-1),("right",0,1)):
    def cut(n,start,stop,k,z):
        outside=(start,stop) if v>0 else (f"-({stop})",f"-({start})")
        along=(f"{k}*dots_pitch-grille_w/2",f"{k}*dots_pitch+grille_w/2")
        box(f"{n} {side} {k}",*((along,outside) if axis else (outside,along)),z,"cut","Body")
    end="grille_rear" if side=="rear" else "S/2+1"
    for k in range(-3,4):
        cut("Roof grille","grille_outer" if abs(k)==3 else "grille_inner",end,k,("H-wall-0.5","H+1"))
        if side!="rear": cut("Side grille","S/2-wall-0.5","S/2+1",k,("grille_z","H+1"))
slot_box("Front air",(f"-{L}",L),("-S/2-1","-S/2+wall+0.5"),"slot_z_air"); rows(["Front air"],3)
P="dots_pitch"; m=2   # the dots form a circle of 5 rows: change m for more or fewer
for r in range(-m,m+1):
    n=max(k for k in range(m+1) if (k*k+r*r)**.5<=m+0.3)
    name=f"Dots row {r}"
    cyl(name,f"{-n}*{P}",f"{r}*{P}","H-wall-0.5","H+1","dots_d","cut","Body")
    if n: a("solid.pattern.rectangular",features=[name],dir1=[1,0,0],count1=2*n+1,spacing1=P,name="Series "+name)
# --- FRAME: printed lying on its back ---
G="S/2-wall-gap"
box("Base",(f"-({G})",G),(f"-({G})",G),(0,"base_t"),"new",body="Frame")
b=val(G)
a("solid.fillet",body="Frame",edges=[[i*b,-b,val("base_t/2")] for i in(1,-1)],radius="R-wall-gap",name="Base corners")
a("solid.chamfer",body="Frame",edges=[[i*b,b,val("base_t/2")] for i in(1,-1)],distance=4,name="Base chamfers")
box("Back",("-(S/2-10)","S/2-10"),(G+"-back",G),(0,"H-6"),"join","Frame")
for n,z in(("Divider","z_div"),("Tuya shelf","z_tuya")):
    box(n,("-(S/2-3.5)","S/2-3.5"),("-(S/2-2.5)",G),(z,f"{z}+shelf"),"join","Frame")
    for i in(-1,1):   # 45 degree chamfers of the rear corners, made as cuts so they follow the shelf height
        e=f"{i}*(S/2-3.5)"
        a("sketch.create",plane="XY",offset=f"{z}-0.5",name=f"Chamfer sketch {n} {i}")
        a("sketch.line",points=[[f"{e}-{i}*6.5",G],[e,G],[e,f"{G}-6.5"]],closed=True); a("sketch.finish")
        a("solid.extrude",distance="shelf+1",operation="cut",targets=["Frame"],name=f"Chamfer {n} {i}")
    for i,l in((-1,"left"),(1,"right")):
        box(f"{n} notch {l}",("-(S/2-2)","-(S/2-9.8)") if i<0 else ("S/2-9.8","S/2-2"),("-(S/2-2)","-(S/2-9.8)"),(f"{z}-1",f"{z}+shelf+1"),"cut","Frame")
box("Cable opening",(-13,13),(-12,21),("z_tuya-1","z_tuya+shelf+1"),"cut","Frame")
for i in(-1,1): box(f"Sensor cable pass {i}",(-21,-2) if i<0 else (2,21),(7,25),("z_div-1","z_div+shelf+1"),"cut","Frame")
for c in(-1,1):
    for d in(-1,1):
        x=f"{c}*sens_x+{d}*sens_post/2"
        box(f"Sensor post {c} {d}",(f"{x}-sens_post_w/2",f"{x}+sens_post_w/2"),("sens_y","sens_y+6"),("base_t-0.5","z_div+0.5"),"join","Frame")
# ESP32 standing on the divider, pins to the rear: top row -> Tuya, bottom row -> sensors
for i in(-1,1): box(f"ESP post {i}",(f"{i}*esp_post_x-esp_post_w/2",f"{i}*esp_post_x+esp_post_w/2"),("esp_y","esp_y+6"),("z_div+shelf-0.5","z_tuya+0.5"),"join","Frame")
T="z_tuya+shelf+tuya_below"; T0="z_tuya+shelf-0.5"
DX="sqrt(tuya_holes_cc*tuya_holes_cc-tuya_holes_offset*tuya_holes_offset)/2"
def side_profile(name,x,width,pt):   # side profile, extruded along X
    a("sketch.create",plane="YZ",offset=f"{x}-({width})/2",name="Sketch "+name)
    a("sketch.line",points=pt,closed=True); a("sketch.finish")
    a("solid.extrude",distance=width,operation="join",targets=["Frame"],name=name)
for n,x,y,v in(("A","tuya_foot_x","tuya_foot_y",0),("B",f"tuya_holes_x-{DX}","tuya_holes_y-tuya_holes_offset/2",1),
               ("C",f"tuya_holes_x+{DX}","tuya_holes_y+tuya_holes_offset/2",1)):
    cyl(f"Tuya foot {n}",x,y,T0,T,"tuya_foot_d","join","Frame")
    # 45 degree gusset towards the back: avoids supports
    side_profile(f"Gusset {n}",x,"tuya_foot_d",[[y,T0],[f"{y}+2+tuya_below+0.5",T0],[f"{y}+2",T],[y,T]])
    if v:
        # the foot widens at the bottom to hold the nut (4 mm more than the nut)
        M="(nut+4)/2"; Z=f"{T}-4"
        side_profile(f"Nut seat {n}",x,"nut+4",[[f"{y}-{M}",T0],[f"{y}+{M}+tuya_below-3.5",T0],[f"{y}+{M}",Z],[f"{y}-{M}",Z]])
        cyl(f"Tuya screw {n}",x,y,"z_tuya-1",f"{T}+1","screw_hole","cut","Frame")
        a("sketch.create",plane="XY",offset="z_tuya-1",name=f"Nut sketch {n}")
        k="(nut+nut_gap)/sqrt(3)"
        a("sketch.line",points=[[f"{x}+({k})*{c}" if c else x,f"{y}+({k})*{d}"] for c,d in((0,1),("sqrt(3)/2",.5),("sqrt(3)/2",-.5),(0,-1),("(-sqrt(3)/2)",-.5),("(-sqrt(3)/2)",.5))],closed=True)
        a("sketch.finish")
        a("solid.extrude",distance="shelf+tuya_below+1-nut_depth",operation="cut",targets=["Frame"],name=f"Nut {n}")
U=f"{T}-usb_hole_drop"
box("USB opening",("-usb_hole_w/2","usb_hole_w/2"),(G+"-back-0.6","S/2"),(f"{U}-usb_hole_h/2",f"{U}+usb_hole_h/2"),"cut","Frame")
box("Vent",("-vent_w/2","vent_w/2"),(G+"-back-0.6","S/2"),("vent_z-slot/2","vent_z+slot/2"),"cut","Frame"); rows(["Vent"],2)
box("Vent ESP",("-vent_w/2","vent_w/2"),(G+"-back-0.6","S/2"),("vent_esp_z-slot/2","vent_esp_z+slot/2"),"cut","Frame"); rows(["Vent ESP"],3)
for i,l in((-1,"left"),(1,"right")): cyl(f"Screw pass {l}",f"{i}*{V}",f"-{V}",-1,"base_t+1","screw_hole","cut","Frame")
# --- INSERTS for the USB hole: flange on the plate, next to the case ---
for k,(t,q) in enumerate((("small","s"),("medium","m"),("large","l"))):
    B="usb-insert-"+t; x=f"{k-1}*(usb_hole_w+7)"; y="-(S/2+20)"
    def part(n,l,h,z,op):
        box(n,(f"{x}-({l})/2",f"{x}+({l})/2"),(f"{y}-({h})/2",f"{y}+({h})/2"),z,op,None if op=="new" else B,B if op=="new" else None)
    part("Insert flange "+t,"usb_hole_w+ins_rim","usb_hole_h+ins_rim",(0,"ins_flange"),"new")
    part("Insert plug "+t,"usb_hole_w-ins_gap","usb_hole_h-ins_gap",("ins_flange-0.1","ins_flange+ins_depth"),"join")
    part("Insert opening "+t,f"ins_{q}_w",f"ins_{q}_h",(-1,"ins_flange+ins_depth+1"),"cut")
# --- PLACEHOLDERS of the parts (not printed) ---
for i,l in((-1,"left"),(1,"right")): cyl(f"Screw head {l}",f"{i}*{V}",f"-{V}",-2,0,4,"new",body=f"x Screw head {l}")
cyl("Tuya",0,-0.2,T,f"{T}+1.6","tuya_d","new",body="x Tuya")
box("Tuya cut",(23.5,31),(-31,8),(f"{T}-1",f"{T}+3"),"cut","x Tuya")
box("Tuya side",(-31,-26.5),(-31,31),(f"{T}-1",f"{T}+3"),"cut","x Tuya")
cyl("LED",0,0,f"{T}+1.6",f"{T}+12",38,"new",body="x LED")
box("USB",(-4,4),(26,30.3),(f"{T}-2.8",T),"new",body="x USB")
box("Plug",(-5.5,5.5),(30.5,54),(f"{T}-5",f"{T}+2.2"),"new",body="x Plug")
box("ESP32",("-esp_len/2","esp_len/2+1.5"),(-9.6,-8),("z_div+shelf","z_div+shelf+esp_w"),"new",body="x ESP32")
box("ESP module",(0,25.5),(-12.8,-9.6),("z_div+7","z_div+25"),"new",body="x Module")
box("Dupont 1",(-19,19),(-8,9.4),("z_div+2.2","z_div+4.8"),"new",body="x Dupont 1")
box("Dupont 2",(-19,19),(-8,9.4),("z_div+esp_w-0.8","z_div+esp_w+1.8"),"new",body="x Dupont 2")
for n,c in(("SHT41","-sens_x"),("SGP","sens_x")):
    box(n,(f"{c}-sens_w/2",f"{c}+sens_w/2"),("sens_y-1.6","sens_y"),("base_t+0.8","base_t+0.8+sens_h"),"new",body="x "+n)
    box("Wires "+n,(f"{c}-6.5",f"{c}+6.5"),(-21,-4),(6,9),"new",body="x Wires "+n)
# wire paths (y,z) plus the worst sideways offset x
def wire(n,pt,dx):
    l=sum(((p[0]-q[0])**2+(p[1]-q[1])**2)**.5 for p,q in zip(pt,pt[1:])); print(f"{n}: {(l*l+dx*dx)**.5:.0f} mm")
wire("ESP32 -> SHT41",[(9.4,25.5),(14,24),(14,12),(5,7.5),(-4,7.5)],32)
wire("ESP32 -> Tuya (D25, at the edge)",[(9.4,49.5),(13,52),(8,60),(-6,64)],25)
json.dump({"commands":C},open("case.json","w"),ensure_ascii=False,indent=0)
print(len(C))
