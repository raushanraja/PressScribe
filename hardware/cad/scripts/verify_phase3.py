"""Run with FreeCAD on PYTHONPATH. Audit saved CAD and exported print meshes."""
import itertools
import math
from pathlib import Path
import sys
import re
import FreeCAD as App
import Part
import Mesh

root = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]
doc = App.openDocument(str(root / "MainBodyPhase3.FCStd"))
parts = {o.Name: o.Shape for o in doc.Objects if hasattr(o, "Shape") and o.Shape.Solids}
body, lid = parts["Body"], parts["Lid"]
V = App.Vector
errors = []


def check(ok, label):
    if not ok:
        errors.append(label)
        print("FAIL", label)


def clear(a, b):
    return a.common(b).Volume < 1e-6


check(len(parts) == 24, "expected 24 solids")
for name, shape in parts.items():
    check(shape.isValid() and len(shape.Solids) == 1, name + " single valid solid")
for (a, x), (b, y) in itertools.combinations(parts.items(), 2):
    check(clear(x, y), a + " vs " + b)
print("Checked", len(parts), "solids and", len(parts)*(len(parts)-1)//2, "pairs")
# A padded rectangular pouch must drop vertically into the open body.
check(clear(body, Part.makeBox(25.4,36.4,14,V(-.5,-23.2,1.5))), "pouch insertion margin")
gap = lid.distToShape(parts["Env_battery"])[0]
print(f"Minimum lid to battery gap: {gap:.3f} mm")
check(gap >= 0.599, "battery to skirt clearance")
check(clear(body, parts["Env_usb"]), "USB shell")
def check_screws(base, cover):
    # Independent dimensions from the printed Phase 2 body and lid meshes.
    for x,y,r,low,upper in [(-21.5,23.1,1.25,9.,1.25),(22.5,22.1,1.255,8.1,1.5975)]:
        def solid(obj,dx,z):
            return obj.isInside(V(x+dx,y,z),1e-6,False)
        check(clear(base,Part.makeCylinder(r-.001,12,V(x,y,1))),"open path to blind end")
        check(solid(base,0,.999) and not solid(base,0,1.001),"1 mm floor")
        for z in (1.01,4,7.999):
            check(solid(base,r+.001,z) and not solid(base,r-.001,z),"7 mm body bore")
        check(not solid(base,r+.01,8.001),"post top")
        check(not solid(cover,2,low-.001) and solid(cover,2,low+.001),"guide length")
        for z in (low+.001,(low+13)/2,12.999):
            radius = r+(upper-r)*(z-low)/(13-low)
            check(not solid(cover,radius-.001,z) and solid(cover,radius+.001,z),"lid profile")
        check(clear(cover,Part.makeCylinder(2.499,2,V(x,y,13))),"head clearance")
        check(solid(cover,2.49,low+.05) and solid(cover,3.37,11.5),"reinforced sleeve and shoulder")
        check(solid(cover,2,12.999) and solid(cover,2.501,14),"5 x 2 head seat")
        check(clear(base,Part.makeCylinder(2.64,5,V(x,y,8))),"guide socket")
        check(clear(base,Part.makeCylinder(3.54,1.69,V(x,y,11.31))),"shoulder socket")
        check(clear(cover,Part.makeCylinder(r-.001,12,V(x,y,1))),"aligned screw axis")

check_screws(body,lid)
mic = parts["Env_mic"]
check(parts["Env_mic_chip"].BoundBox.ZMin >= mic.BoundBox.ZMax-1e-6, "chip up")
# Isolate the front arc of the actual seat above the floor. Include the
# entire available +Y play, not only the nominal USB insertion position.
centre = mic.BoundBox.Center
collar = body.common(Part.makeBox(3.6,8,1.8,V(centre.x-1.8,1,1.5001)))
for offset, minimum in [(0,4.6),(.4,4.2),(.7,3.9)]:
    esp = parts["Env_esp"].copy()
    esp.translate(V(0,offset,0))
    gap = esp.distToShape(collar)[0]
    print(f"ESP +{offset:.1f} mm: collar {gap:.2f}, mic PCB {esp.distToShape(mic)[0]:.2f} mm")
    check(gap >= minimum-1e-6 and clear(esp,body), "mic collar vs ESP travel")
# The Ø16.4 collar also has to clear the carrier, wall and screw post.
outer = Part.makeCylinder(8.2,1.7,V(centre.x,centre.y,1.5))
nearby = [Part.makeBox(27.3,.8,9.9,V(-6.15,13.25,1.5)),
          Part.makeBox(27.5,3.75,9.9,V(-6.35,14.05,1.5)),
          Part.makeCylinder(2.4,11.5,V(-21.5,23.1,1.5)),
          Part.makeBox(2,40,13,V(-27,-20,0))]
check(all(outer.distToShape(item)[0] >= 1 for item in nearby), "collar perimeter clearance")
check(clear(body,Part.makeCylinder(7.18,12,V(-15.5,12.5,2.3))), "mic drop path")
check(body.distToShape(mic)[0] < 1e-6, "PCB on seat")
check(clear(body,Part.makeCylinder(5.2,.79,V(-15.5,12.5,1.51))), "open chamber")
check(lid.isInside(V(-15.5,12.5,14),1e-6,False), "closed lid over mic")
for x in (-3,0,3):
    for y in (-2.1,0,2.1):
        check(clear(body,Part.makeCylinder(.69,1.51,V(-15.5+x,12.5+y,0))), f"grille {x},{y}")
check(clear(body, Part.makeBox(24.6,1.6,11,V(-4.9,16.2,2.6))), "tact strip insertion")


def inside(s, x, y, z):
    return s.isInside(V(x,y,z),1e-6,False)


def translated(s, x=0, y=0, z=0):
    result = s.copy()
    result.translate(V(x,y,z))
    return result


def carrier_checks(housing, cover):
    strip = parts["TactBoard"]
    check(abs(strip.distToShape(cover)[0]-.15)<1e-5, "keeper clearance")
    for shift in (-.25,.25):
        for offset in (-.15,.15):
            moved = translated(strip,shift,offset)
            check(clear(housing,moved), "strip at lateral and depth limits")
            check(not clear(housing,translated(moved,y=offset*.2)), "positive stop")
    check(clear(housing, Part.makeBox(25.8,1.98,6.6,V(-5.9,14.06,4.7))), "open channel")
    check(clear(housing, Part.makeBox(1.6,1.98,8,V(-6.6,14.06,4.66))), "wire exit")
    check(clear(cover,translated(strip,z=.25)), "top clearance")
    check(not clear(cover,translated(strip,z=.26)), "keeper limits lift")
    check(clear(cover,translated(strip,y=-.15)), "lip at rear stop")
    check(not clear(cover,translated(strip,y=-.17)), "lip bears on PCB")
    for x in (-1.6,2.9,7.4,11.9,16.4):
        check(inside(cover,x,15.5,10), "retaining lip between joints")
        check(inside(housing,x,15.5,2.8), "lower edge guide")
    for x in (2.9,11.9):
        for dx in (-.69,.69):
            check(inside(housing,x+dx,20,10.5), "divider width")
    for i,x in enumerate((-1.6,7.4,16.4),1):
        cap = parts[f"SideButton{i}"]
        check(abs(cap.BoundBox.YMin-25.3)<1e-5, "flange location")
        switch = parts[f"Env_tact{i}"]
        check(abs(cap.BoundBox.YMin-switch.BoundBox.YMax-.2)<1e-6, "cap free travel")
        for dx in (-.25,.25):
            for dy in (-.15,.15):
                shifted = translated(switch,dx,dy)
                check(clear(housing,shifted) and clear(cap,shifted), "switch play")
                # 3.5 mm fixed section plus a compressible 3.8 mm actuator.
                base = Part.makeBox(6,3.5,6,V(x-3+dx,17.8+dy,4))
                check(clear(base,translated(cap,y=-1.35)), "cap vs switch base")

        check(not inside(housing,x,15.5,7), "no backing pad")
        check(clear(cap,translated(switch,y=.15)), "no preload")
        check(clear(cover,translated(cap,y=-.75)), "full click travel")
        check(clear(housing,Part.makeBox(6,7.3,11,V(x-3,17.65,4))), "switch insertion")
        check(clear(housing,Part.makeCylinder(2.29,2.2,V(x,25.5,7),V(0,1,0))), "cap bore")
        # The flange and stem must also drop inside the open shell before
        # pushing the stem through the hole, with the switch strip absent.
        check(clear(housing, Part.makeBox(6.5,.8,11,V(x-3.25,20.55,3.75))), "cap drop flange")
        check(clear(housing, Part.makeBox(4.2,3.5,10,V(x-2.1,21.35,4.9))), "cap drop stem")
        for depth in (0,.2,.35,.75,.85,1.35,4.25,5.25):
            pressed = translated(cap,y=-depth)
            check(clear(housing,pressed) and clear(cover,pressed), f"cap {i} at {depth}")
        for dx in (-2.25,2.25):
            for z in (3.75,10.25):
                pin = Part.makeBox(.7,3,.7,V(x+dx-.35,14.8,z-.35))
                check(clear(strip,pin), "pin through strip")
                # Swept 1.4 mm wide joint, 1.8 mm projection including solder,
                # through full lateral play and rear travel, from above.
                joint = Part.makeBox(1.9,1.95,14-z+.7,V(x+dx-.95,14.25,z-.7))
                check(clear(housing,joint), f"solder insertion at {x+dx},{z}")
                check(clear(cover,Part.makeBox(1.9,1.95,1.65,V(x+dx-.95,14.25,z-.7))), "solder vs lid")


def mic_key_checks(housing, cover):
    pcb, cap, switch = (parts[n] for n in ("MicBoard","MicButton","Env_key"))
    check(abs(pcb.distToShape(mic)[0]-.7)<1e-5, "raised board to mic PCB")
    check(abs(pcb.distToShape(cover)[0]-.15)<1e-5, "lid pressure pad")
    check(abs(cap.BoundBox.YMin-switch.BoundBox.YMax-.2)<1e-6, "mic key take-up")
    check(abs(cap.optimalBoundingBox(False).YMax-29.6)<1e-5, "mic button projection")
    check(clear(housing,Part.makeCylinder(3.74,2.2,V(-13.8,25.5,8),V(0,1,0))), "mic bore")
    for probe in (Part.makeBox(8.8,.8,11,V(-18.2,20.7,3.6)),
                  Part.makeBox(7,4,10,V(-17.3,21.5,4.5)),
                  Part.makeBox(12.6,1.6,10,V(-21.4,18,4.5)),
                  Part.makeBox(6,5,10,V(-16.8,19.6,5))):
        check(clear(housing,probe) and clear(mic,probe), "mic key drop path")
    for d in (0,.2,.35,.85,1.35,2,3,4.1):
        moved = translated(cap,y=-d)
        check(clear(housing,moved) and clear(cover,moved),f"mic key sweep {d}")
    for dx,dy,dz in itertools.product((-.25,.25),(-.15,.15),(0,.25)):
        board = translated(pcb,dx,dy,dz)
        tact = translated(switch,dx,dy,dz)
        for obj in (board,tact):
            check(all(clear(obj,p) for p in (housing,cover,mic,cap)), "mic board play")
        for axis,extra in (('x',dx*.2),('y',dy*.2),('z',.05 if dz else -.05)):
            beyond = translated(board,**{axis:extra})
            check(not clear(housing,beyond) or not clear(cover,beyond), "mic board stop "+axis)
        base = Part.makeBox(6,3.5,6,V(-16.8+dx,19.6+dy,5+dz))
        check(clear(base,translated(cap,y=-1.35)), "mic key vs fixed tact base")
    for x,z in itertools.product((-17.05,-10.55),(5.75,10.25)):
        check(clear(pcb,Part.makeBox(.7,3,.7,V(x-.35,16.6,z-.35))), "mic pin")
        joint = Part.makeBox(1.9,2.1,14-z+.7,V(x-.95,16.05,z-.7))
        check(all(clear(p,joint) for p in (housing,mic,parts["Env_mic_chip"])), "mic solder sweep")
        check(clear(cover,Part.makeBox(1.9,2.1,1.65,V(x-.95,16.05,z-.7))), "installed mic solder vs lid")
    # Separate signal and return lanes from the two solder columns.
    for x in (-17.05,-10.55):
        for route in (Part.makeBox(.8,17.8,.8,V(x-.4,-1,9.85)),
                      Part.makeBox(.8,.8,3.5,V(x-.4,-1,7.15)),
                      Part.makeBox(.8,.8,5.3,V(x-.4,16.1,5.35))):
            for name,obj in parts.items():
                check(clear(obj,route),"mic key lead vs "+name)
    print("Mic button: 0.25 radial, 0.05–0.35 take-up, 0.70 board-to-mic gap (mm)")


mic_key_checks(body,lid)
carrier_checks(body,lid)
# Check the actual shell and the closed envelope, including the dished face.
bounds = [obj.optimalBoundingBox(False) for obj in parts.values()]
for ax, size, overall in zip("XYZ",(54,53.6,13),(54,55.6,16.4)):
    check(abs(getattr(body.BoundBox,ax+"Length")-size)<1e-5,"shell dimension "+ax)
    span = max(getattr(b,ax+"Max") for b in bounds)-min(getattr(b,ax+"Min") for b in bounds)
    check(abs(span-overall)<1e-5,"closed dimension "+ax)
# Reserve space for six breakout leads on the ESP-facing edge, plus two
# pouch leads above the divider. These are routing volumes, not a pinout.
harnesses = {
    "mic breakout": [Part.makeBox(2.4,1.6,5.8,V(-15,7,3.8)),
                     Part.makeBox(2.4,9.6,1.6,V(-15,-1,8.0)),
                     Part.makeBox(2.4,1.6,2.45,V(-15,-1,7.15))],
    "battery": [Part.makeBox(4.6,1.7,5.05,V(-15.35,2.35,2.85)),
                Part.makeBox(13.35,3.6,1.7,V(-15.35,2.35,6.2)),
                Part.makeBox(1.7,3.6,6.3,V(-3.7,2.35,6.2)),
                Part.makeBox(6,3.6,1.7,V(-3.7,2.35,10.8))],
}
for circuit,route in harnesses.items():
    for cable in route:
        for name,part in parts.items():
            check(clear(cable,part),circuit+" wire vs "+name)
        for x,width,z in ((-17.05,.8,9.85),(-10.55,.8,9.85)):
            check(clear(cable,Part.makeBox(width,18.5,width,V(x-width/2,-1.05,z))),
                  circuit+" vs switch harness")

for a,b in itertools.product(*harnesses.values()):
    check(clear(a,b),"mic leads vs battery leads")

# Distances from each polyline to every solid include the insulation radius.
from side_harness import switch_paths, WIRE_RADIUS

obstacles = dict(parts)
obstacles["strip at rear stop"] = Part.makeBox(25.1,1.9,9.05,V(-5.15,16.05,2.6))
for circuit, boxes in harnesses.items():
    obstacles[circuit] = Part.makeCompound(boxes)
for x in (-17.05,-10.55):
    obstacles[f"mic key {x}"] = Part.makeBox(.8,17.8,.8,V(x-.4,-1,9.85))
for x in (-3.85,.65,5.15,9.65,14.15,18.65):
    for z in (3.75,10.25):
        obstacles[(x,z)] = Part.makeBox(1.9,1.95,1.65,V(x-.95,14.25,z-.7))
routes = {}
for name, curves in switch_paths().items():
    path = Part.makeCompound([Part.makeLine(V(*a),V(*b)) for curve in curves
                              for a,b in zip(curve,curve[1:]) if V(*a).distanceToPoint(V(*b))>1e-6])
    contacts = {(curve[0,0],curve[0,2]) for curve in curves}
    gaps = [(path.distToShape(s)[0]-WIRE_RADIUS, str(k))
            for k,s in obstacles.items() if k not in contacts]
    gaps.extend((path.distToShape(other)[0]-2*WIRE_RADIUS, key) for key,other in routes.items())
    gap, nearest = min(gaps)
    print(f"Ø1.1 lead {name} minimum modeled gap {gap:.3f} mm to {nearest}")
    check(gap > .15, f"lead {name} vs {nearest}")
    routes[name] = path

# Probe the lower ramp and upper shoulder independently on each lid snap.
for x,y,width in ((-19.8,-24,2.4),(-1.4,-24.65,8),(10,-24.65,8)):
    reach = .35 if x < -10 else .30
    for dx in (0,-width/2+.12,width/2-.12):
        check(not inside(lid,x+dx,y-.1,7.6) and inside(lid,x+dx,y-reach+.01,8.4), "snap entry")
        check(not inside(body,x+dx,y-.3,8.4) and inside(body,x+dx,y-.3,9.6), "snap pocket")
        check(inside(body,x+dx,y-.55,8.4), "solid pocket back")
    moving = lid.common(Part.makeBox(width,2,4.4,V(x-width/2,y-.4,7)))
    moving.translate(V(0,reach,0))
    for name in ("Env_esp","Env_battery","Env_usb"):
        check(clear(moving,parts[name]),"snap deflection vs "+name)
    if x> -10:
        check(clear(moving,translated(parts["Env_battery"],y=-.3)), "snap at pouch limit")
check(abs(parts["TactBoard"].BoundBox.YMin-16.2)<1e-6,"strip moved back 0.50")
check(abs(parts["Env_battery"].BoundBox.YMin+23)<1e-6,"36 mm pouch position")
check(abs(parts["Env_battery"].distToShape(body.common(Part.makeBox(25,50,10,V(0,-25,1.51))))[0]-.25)<1e-5, "pouch partition gap")
for i,x in enumerate((-17.55,-8.55),1):
    pin = parts[f"ResetPlunger{i}"]
    check(abs(pin.BoundBox.XLength-7.2)<1e-5, "reset capture")
    check(abs(pin.BoundBox.ZMax-16.4)<1e-5 and abs(lid.BoundBox.ZMax-15)<1e-5, "flat lid and reset height")
    for depth in (0,.3,.8,1.3):
        moved = translated(pin,z=-depth)
        check(clear(body,moved) and clear(lid,moved), "reset sweep")
    check(clear(lid,Part.makeCylinder(2.99,6.5,V(x,-15.2,10))), "reset bore")
for x in (-20.5,-5.6):
    check(inside(lid,x,-6.8,7.55), "ESP anti-lift stop")
for x,y in [(-21.5,25.55),(24.95,22.1)]:
    check(inside(body,x,y,7), "post web")
def lid_print_volume(mesh, shape, radii):
    for z in (.001,.199,.201):
        loops = mesh.crossSections([((0,0,z),(0,0,1))])[0]
        widths = sorted(max(v[0] for v in loop)-min(v[0] for v in loop)
                        for loop in loops)[:-1]
        check(len(widths)==len(radii) and all(abs(w-2*r)<.02 for w,r in zip(widths,radii)),
              "lid holes open from first layer at original diameters")
    return shape.Volume


names = ["MicButton","MicBoard","Body","Lid","TactBoard","SideButton1","SideButton2","SideButton3","ResetPlunger1","ResetPlunger2"]
for name in names:
    stem = re.sub(r"(?<!^)(?=[A-Z0-9])", "_", name).lower()
    for path in (root / "Prints" / f"MainBodyPhase3-{name}.3mf", root / "analysis" / "phase3" / f"{stem}.stl"):
        mesh = Mesh.Mesh(str(path))
        check(mesh.isSolid() and mesh.countComponents()==1 and not mesh.hasNonManifolds()
              and not mesh.hasSelfIntersections(), path.name + " watertight connected mesh")
        volume = parts[name].Volume
        if name == "Lid" and path.suffix == ".3mf":
            volume = lid_print_volume(mesh, parts[name], (2.5,2.5,3,3))
        check(abs(mesh.Volume/volume-1)<.002, path.name+" volume")
        if path.suffix == ".3mf":
            check(abs(mesh.BoundBox.ZMin)<1e-4, name+" bed placement")
        print(path.name, mesh.CountFacets, "triangles", round(mesh.Volume,2), "mm³")
# Verify the cutting template independently of the two mesh formats.
def drill_pattern(filename):
    dxf = (root/"analysis"/"phase3"/filename).read_text().splitlines()
    codes = list(zip(map(int,dxf[::2]),dxf[1::2]))
    holes = []
    for i,(code,value) in enumerate(codes):
        if code==0 and value.strip()=="CIRCLE":
            data = {}
            for tag,number in codes[i+1:]:
                if tag==0:
                    break
                if tag in (10,20,40):
                    data[tag]=round(float(number),4)
            holes.append((data[10],data[20],data[40]))
    return sorted(holes)


check(drill_pattern("mic_board.dxf") == [(x,z,.65) for x in (4.35,10.85)
      for z in (1.25,5.75)], "mic key DXF pitch")
holes = drill_pattern("tact_board.dxf")
expected = [(round(x+dx,4),z,.65) for x in (3.3,12.3,21.3)
            for dx in (-2.25,2.25) for z in (1.15,7.65)]
check(sorted(holes)==sorted(expected),"twelve DXF pin centres and radii")
test_dir = root / "Prints" / "SideButtonTest"
test = App.openDocument(str(test_dir/"SideButtonTest.FCStd"))
section = {o.Name:o.Shape for o in test.Objects if hasattr(o,"Shape")}
check(len(section)==12, "twelve test solids including switches")
for name, shape in section.items():
    check(shape.isValid() and len(shape.Solids)==1, name+" test solid")
    check(abs(parts[name].common(shape).Volume-shape.Volume)<1e-4, name+" production match")
    if name.startswith("Env_"):
        continue
    m = Mesh.Mesh(str(test_dir/f"Test-{name}.3mf"))
    check(m.isSolid() and m.countComponents()==1 and not m.hasNonManifolds()
          and not m.hasSelfIntersections(), "test mesh "+name)
    volume = lid_print_volume(m, shape, (2.5,2.5)) if name=="Lid" else shape.Volume
    check(abs(m.Volume/volume-1)<.002 and abs(m.BoundBox.ZMin)<1e-4, name+" test bed/volume")
    print("Test",name, m.CountFacets,"triangles",round(m.Volume,2),"mm³")
for a,b in itertools.combinations(section,2):
    check(clear(section[a],section[b]), "test collision "+a+" vs "+b)
mic_key_checks(section["Body"],section["Lid"])
carrier_checks(section["Body"],section["Lid"])
check_screws(section["Body"],section["Lid"])

def check_esp(model):
    base, top, pcb = (model[k] for k in ("Body","Lid","Env_esp"))
    # Verify the -X catch and its recess on the production parts and coupon.
    for y in (-4.88,-1,2.88):
        check(inside(top,-25.34,y,8.4) and not inside(top,-25.1,y,7.65),"long edge ramp")
        check(not inside(base,-25.49,y,8.4) and inside(base,-25.51,y,8.4),"long edge recess")
        check(inside(base,-25.2,y,9.45) and inside(base,-25.2,y,7.35),"pocket shoulders")
    for y in (-5.05,3.05):
        check(inside(base,-25.2,y,8.4) and not inside(top,-25.2,y,8.4),"long pocket ends")
    tongue = top.common(Part.makeBox(2,8,5,V(-25.5,-5,7)))
    flexed = translated(tongue,x=.35)
    check(clear(base,flexed),"side catch retracted")
    for key,part in model.items():
        if key.startswith("Env_"):
            check(clear(flexed,part),"long skirt flex vs "+key)
    check(clear(flexed,Part.makeBox(18.4,24.4,4.5,V(-22.25,-24,2.85))),"long snap vs full board play")
    check(abs(pcb.BoundBox.ZMin-2.85)<1e-6, "raised PCB height")
    pads=base.common(Part.makeBox(18.4,24.4,.1,V(-22.25,-24,2.75)))
    check(len(pads.Solids)==4 and all(abs(a.Volume-v)<1e-6
          for a,v in zip(sorted(pads.Solids,key=lambda s:s.Volume),[.128,.128,.294,.294])), "four corner contacts")
    for x in (-19.05,-7.05):
        foot=Part.makeBox(.7,1.65,1.2,V(x-.35,-24.1,1.55))
        check(foot.cut(base).Volume<1e-6,"USB step tied to wall")
    for x in (-18.55,-7.55):
        foot=Part.makeBox(.9,2.2,1.3,V(x-.45,-1.7,1.5))
        check(foot.cut(base).Volume<1e-6,"rear step tied to stop")
    check(abs(top.distToShape(pcb)[0]-.2)<1e-6,"anti-lift clearance")
    for x in (-21.95,-6.35):
        check(clear(base,Part.makeBox(2.2,23.5,1.99,V(x,-23.8,.86))),"solder trench open")
    # The USB-side wall must bear on both PCB corners, even at full lateral play.
    check(abs(pcb.BoundBox.YMin+23.8)<1e-6 and abs(model["Env_usb"].BoundBox.YMin+25.9)<1e-6,"wall datum")
    for x in (-21.85,-6.55):
        shoulder=Part.makeBox(2.3,.4,1,V(x,-24.4,3))
        check(shoulder.cut(base).Volume<1e-6,"continuous USB wall bearing")
    # Sample USB-first insertion about the top front edge, before the battery.
    poses = [(12,2.3,.2+i*.5) for i in range(24,-1,-1)]
    poses += [(12,i*.1,.2) for i in range(22,-1,-1)]
    poses += [(i,0,.2*i/12) for i in range(11,-1,-1)]
    for key in ("Env_solder1","Env_solder2","Env_usb","Env_esp","Env_power_pair","Env_power_pads","Env_gpio_leads"):
        obj=model[key]
        bb=obj.BoundBox
        for angle,dy,dz in poses:
            moving=obj.copy()
            moving.rotate(V(0,-23.8,7.15),V(1,0,0),angle)
            moving.translate(V(0,dy,dz))
            if moving.BoundBox.ZMin < 13 and not clear(base,moving):
                check(False,f"angled insertion {key} {angle} {dy} {dz} {base.common(moving).BoundBox}")
                break
        if key == "Env_usb":
            for dx,dy,dz in itertools.product((-.2,.2),(-.2,0,.7),(0,.2)):
                moved=obj.copy()
                moved.translate(V(dx,dy,dz))
                check(clear(base,moved) and clear(top,moved),"rounded socket at full play")
        else:
            check(clear(base, Part.makeBox(bb.XLength+.4,bb.YLength+.9,bb.ZLength,
                  V(bb.XMin-.2,bb.YMin-.2,bb.ZMin))),"whole sliding range "+key)
        if key in ("Env_power_pair","Env_power_pads","Env_gpio_leads"):
            check(abs(bb.ZMin-1.15)<1e-6 and clear(base,Part.makeBox(bb.XLength,bb.YLength,.299,V(bb.XMin,bb.YMin,.851))),"wire channel depth "+key)
        if key.startswith("Env_solder"):
            check(obj.distToShape(base)[0]>.19,"nominal solder gap incl side rails")
            check(abs(bb.ZMin-1.35)<1e-6,"0.50 below joint")
    # Include the relieved corner and the snap reinforcement at full board play.
    envelope=Part.makeBox(18.4,24.4,4.5,V(-22.25,-24,2.85))
    check(clear(base,envelope) and clear(top,envelope),"both PCB corners through full travel and lift")
    for x in (-17.55,-8.55):
        check(clear(top,Part.makeCylinder(2.99,6.5,V(x,pcb.BoundBox.YMin+8.6,10))),"bore tracks board")
    check(clear(base,Part.makeBox(9.5,25,3.6,V(-17.8,-23.99,3.75))),"unobstructed front view through port")
    # Phase 2 exterior 9.5 x 3.6, R0.7, widening 5 degrees inward.
    for depth in (0,2):
        delta=depth*math.tan(math.radians(5))
        y=-26+depth
        for sx,sz in itertools.product((-1,1),repeat=2):
            for angle in (0,math.pi/4,math.pi/2):
                for offset in (-.01,.01):
                    r=.7+delta+offset
                    x=-13.05+sx*(4.05+r*math.cos(angle))
                    z=5.55+sz*(1.1+r*math.sin(angle))
                    check(inside(base,x,y+(.001 if depth==0 else -.001),z)==(offset>0),"Phase 2 USB profile")
    # Only the metal plug enters. Check a conservative 8.4 x 2.6 plug
    # through the wall to the most recessed mating face.
    for dx,lift in itertools.product((-.2,.2),(0,.2)):
        plug=Part.makeBox(8.4,5,2.6,V(-17.25+dx,-30,4.18+lift))
        check(clear(plug,base) and clear(plug,top),"metal plug through Phase 2 port")
    for i,x in enumerate((-17.55,-8.55),1):
        pl=model[f"ResetPlunger{i}"]
        check(abs(pl.BoundBox.ZMin-pcb.BoundBox.ZMax-.30)<1e-6,"reset free play")
        for depth in (0,.3,.8,1.3):
            press=translated(pl,z=-depth)
            check(clear(top,press) and clear(base,press),"reset through guide")
            check(press.BoundBox.ZMax>=15.099,"cap remains accessible")
            flange=Part.makeCylinder(3.6,1,V(x,-15.2,9.6-depth))
            check(flange.BoundBox.ZMin>=pcb.BoundBox.ZMax+.69,"reset flange above board")
        for dx,dy in itertools.product((-.2,.2),(-.2,.7)):
            # The centre of a pin at maximum guide play remains on a Ø3.2 actuator.
            check((dx*dx+dy*dy)**.5+.25 < 1.6,"reset contact alignment")
    print("ESP: four corner steps, 1.35 lift, 0.50 solder floor gap, 0.20 lid gap")


check_esp(parts)
folder=root/"Prints"/"ESP32Test"
esp_doc=App.openDocument(str(folder/"ESP32Test.FCStd"))
trial={o.Name:o.Shape for o in esp_doc.Objects if hasattr(o,"Shape")}
check(len(trial)==11,"ESP coupon part count")
clip=Part.makeBox(31.5,30.6,20,V(-28,-27,-1))
for n,sh in trial.items():
    expected=parts[n].common(clip)
    check(sh.isValid() and len(sh.Solids)==1 and abs(sh.Volume-expected.Volume)<1e-5
          and sh.cut(expected).Volume<1e-5, "production ESP section "+n)
    if n.startswith("Env_"):
        continue
    mesh=Mesh.Mesh(str(folder/f"ESP32-{n}.3mf"))
    volume = lid_print_volume(mesh, sh, (3,3)) if n=="Lid" else sh.Volume
    check(mesh.isSolid() and mesh.countComponents()==1 and not mesh.hasNonManifolds()
          and not mesh.hasSelfIntersections() and abs(mesh.Volume/volume-1)<.002
          and abs(mesh.BoundBox.ZMin)<1e-4,"ESP test mesh "+n)
for a,b in itertools.combinations(trial,2):
    check(clear(trial[a],trial[b]),"ESP trial "+a+" vs "+b)
check_esp(trial)
# Check the actual XY bearing patches on each exported, bed-centred mesh.
def printed_pads(path, cx, cy):
    mesh=Mesh.Mesh(str(path))
    facets=[f for f in mesh.Facets if f.Normal.z>.9999 and
            all(abs(p[2]-2.85)<.0001 for p in f.Points)]
    for x,y,w,d in [(-19.05,-23.2,.8,1.6),(-7.05,-23.2,.8,1.6),
                    (-18.55,-.65,1.4,2.1),(-7.55,-.65,1.4,2.1)]:
        area=sum(f.Area for f in facets if all(abs(p[0]+cx-x)<w/2+.001 and
                 abs(p[1]+cy-y)<d/2+.001 for p in f.Points))
        check(abs(area-w*d)<.001, f"{path.name} pad {x},{y} area")
    print(path.name,"checked four bearing patches at Z 2.85")


printed_pads(root/"Prints"/"MainBodyPhase3-Body.3mf",0,.8)
printed_pads(folder/"ESP32-Body.3mf",-11.75,-11.2)
if errors:
    raise SystemExit(f"{len(errors)} checks failed")
print("PASS — 276 enclosure, 66 side-test and 55 ESP-test pairs, 22 print meshes and 10 STLs")
