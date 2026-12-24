"""Build Phase 3, its print meshes and matching side-button test section (mm)."""
import math
import itertools
import os

import FreeCAD as App
import MeshPart
import Part
from FreeCAD import Vector

OUT = os.environ.get("STTMIC_ROOT", os.path.dirname(os.path.dirname(os.path.abspath(__file__))) if "__file__" in globals() else os.getcwd())
NAME = "MainBodyPhase3"

for d in list(App.listDocuments().values()):
    if d.Name in (NAME, "SideButtonTest", "ESP32Test"):
        raise RuntimeError("Close the existing Phase 3 and test documents before rebuilding")

doc = App.newDocument(NAME)

# ---------------------------------------------------------------- parameters
outer_x, outer_y, outer_r = 54.0, 53.6, 5.0
mid_y = 0.8  # preserve the USB end at -26, extend the button end only
wall, floor, body_h = 2.0, 1.5, 13.0
lid_t, skirt_clear, skirt_t, skirt_h, cavity_r = 2.0, 0.25, 1.0, 6.0, 4.0

batt = (25.0, 36.0, 9.3)
batt_c = Vector(12.2, -5.0, floor)  # 0.30 USB and 0.25 switch end gaps, 0.30 side gaps

# ESP32-S3 SuperMini: PCB 23.5 x 18.0 (Tenstar drawing; the C3 was 22.5 x 17.8).
# Mounted with the LONG axis across the cavity and the USB short edge (18 mm)
# facing the -Y wall -- the USB-C is on the short edge, so the board lies
# rotated 90 deg from the first (wrong) layout.
esp = (18.0, 23.5, 4.3)
esp_lift = 1.35  # Nine 0.15 mm layers above the floor
esp_c = Vector(-13.05, -12.05, floor + esp_lift)  # USB edge 0.20 off the USB wall

# Glue the flat sound-port face onto the annular seat, chip and leads up.
mic_d, mic_pcb_t = 14.0, 1.5
mic_chip = (4.7, 3.8, 1.1)
mic_c = Vector(-15.5, 12.5, floor)
seat_z, chamber_r, pocket_r = floor + 0.8, 5.3, 7.2
posts = [Vector(-21.5, 23.1, 0), Vector(22.5, 22.1, 0)]
# Phase 2 printed pair, translated down 2 mm. The right hole was tapered.
post_r = 2.4
bore_d = (2.50, 2.51)
post_top, bore_depth = 8.0, 7.0
guide_bottom = (9.0, 8.1)
guide_r, shoulder_r, shoulder_z = 2.35, 3.25, 11.6
seat_r, seat_depth = 2.5, 2.0
fit_gap = .30


# button centres: 9.0 mm pitch (was 6.5 = the tact pin pitch) -- at 6.5 the
# stems were only 2.3 mm apart and the Ø6.5 flanges touched (0.0 gap); a
# fingertip on the middle button hit both neighbours.  Span fits between the
# mic pocket (left) and screw post 2 (right).
tact_x = (-1.6, 7.4, 16.4)
tact_dia, tact_z = 4.6, 7.0   # hole in the +Y wall, centre height
# 6x6 tact envelope, mounted vertically (actuator faces +Y toward the wall)
tact_w, tact_d, tact_h = 6.0, 7.3, 6.0
tact_y0 = 17.8                # switch base on front of strip
tact_y1 = tact_y0 + tact_d    # 25.1, actuator face
tact_z0 = tact_z - tact_h / 2  # 4.0
tact_z1 = tact_z + tact_h / 2  # 10.0

# Measured Phase 2 exterior profile, at the reference height above the PCB.
usb_w, usb_h, usb_z = 9.5, 3.6, esp_c.z + 2.7
usb_r = .70

reset_boss_d, reset_hole_d = 8.0, 6.0
boss_above, boss_below = 0.0, 2.4
plunger_pin_d = 3.1
flange_d, flange_t = 7.2, 1.0     # trapped under the boss (Ø6 through-hole)
shaft_d = 5.5                      # 0.25 radial clearance in the guide

# side-button mushroom caps
sb_flange_d, sb_flange_t = 6.5, 0.8    # flange sits inside, against wall face
sb_stem_d = 4.2
sb_proud = 2.0                          # stem protrusion beyond outer face (was 1.5)

button_top = esp_c.z + esp[2]           # 7.15, BOOT/RST caps sit on the module top face
boss_top = body_h + lid_t + boss_above  # 15.0, flush exterior
flange_top = body_h - boss_below        # 10.6, boss-below bottom; flange trapped under it
flange_bottom = flange_top - flange_t   # 9.6
pin_bottom = button_top + 0.30          # no nominal preload
pin_len = flange_bottom - pin_bottom    # 2.15
shaft_len = boss_top - flange_top + 1.4       # 5.8
cav_x = outer_x - 2 * wall
cav_y = outer_y - 2 * wall
front_y = mid_y + cav_y / 2
rear_y = mid_y - cav_y / 2
cap_y = front_y - sb_flange_t
seat_depth_side = 0.5  # recess the context flanges only
# S3 SuperMini BOOT/RST tacts: on the board centreline, 8.6 mm from the USB
# edge, +-4.5 mm off centre (the C3 flanked the USB-C at +-7.0 / 3.0)
reset_xy = [Vector(esp_c.x - 4.5, esp_c.y - esp[1] / 2 + 8.6, 0),
            Vector(esp_c.x + 4.5, esp_c.y - esp[1] / 2 + 8.6, 0)]

# ---------------------------------------------------------------- helpers
def rrect(w, d, h, r, bx=0.0, by=mid_y, bz=0.0):
    s = Part.makeBox(w - 2 * r, d, h, Vector(bx - w / 2 + r, by - d / 2, bz))
    s = s.fuse(Part.makeBox(w, d - 2 * r, h, Vector(bx - w / 2, by - d / 2 + r, bz)))
    for sx in (-1, 1):
        for sy in (-1, 1):
            s = s.fuse(Part.makeCylinder(r, h, Vector(bx + sx * (w / 2 - r),
                                                      by + sy * (d / 2 - r), bz)))
    return s.removeSplitter()


def add(name, shape):
    o = doc.addObject("Part::Feature", name)
    o.Shape = shape
    return o


def box(w, d, h, x0, y0, z0):
    return Part.makeBox(w, d, h, Vector(x0, y0, z0))


# ---------------------------------------------------------------- housing
shell = rrect(outer_x, outer_y, body_h, outer_r).cut(
    rrect(cav_x, cav_y, body_h - floor, cavity_r, bz=floor))

# Ease only the pouch corner (R2.8 inside, R5 outside). The original R4
# left less than 0.01 mm at the cell corner even before adding end play.
shell = shell.cut(Part.makeCylinder(2.8, body_h, Vector(22.2, -21.2, floor)))
shell = shell.cut(box(1.2, 2.8, body_h, 21, -24, floor))
shell = shell.cut(box(2.8, 1.2, body_h, 22.2, -21.2, floor))

# Flat USB-side wall below the snap skirt. No projecting battery rail.
# Ease the internal corner only, keeping the rounded exterior intact.
shell = shell.cut(box(4.05,3.45,12,21,-23.3,floor))
shell = shell.fuse(box(21.6,.7,5,-.6,-24,floor))
shell = shell.cut(box(26,.75,7,-5.8,-24.65,6.5))
shell = shell.fuse(box(.8,39.05,4.5,-1.4,rear_y-1,floor))
# Only the button-side ledge remains, flush with the carrier partition.
by1 = batt_c.y + batt[1] / 2
shell = shell.fuse(box(23,1,2.6,.7,by1+.25,floor))

# Continuous glue land around a shallow shared air space. The collar
# stops below the top of the PCB, leaving the solder pads accessible.
seat = Part.makeCylinder(8.2, seat_z - floor + 0.9, mic_c)
seat = seat.cut(Part.makeCylinder(chamber_r, 2.0, mic_c))
seat = seat.cut(Part.makeCylinder(pocket_r, 1.0, Vector(mic_c.x, mic_c.y, seat_z)))
shell = shell.fuse(seat)
for dx in (-3, 0, 3):
    for dy in (-2.1, 0, 2.1):
        shell = shell.cut(Part.makeCylinder(0.7, floor + 0.2,
                         Vector(mic_c.x + dx, mic_c.y + dy, -0.1)))

# ---- ESP32-S3 board seats --------------------------------------------------
# The board lies rotated (18 across X, 23.5 across Y, USB short edge at -Y).
# 0.2 mm clearance per side (nominal-exact pockets jam on FDM prints);
# Rails stand 2.2 mm above the bearing pads. Leave the long edges open
# underneath the PCB for the solder rows, including insertion travel.
esp_x0, esp_x1 = esp_c.x - esp[0] / 2, esp_c.x + esp[0] / 2   # -22.05 .. -4.05
esp_y0, esp_y1 = esp_c.y - esp[1] / 2, esp_c.y + esp[1] / 2   # -23.8 .. -0.3
esp_clr = 0.2
seat_h = esp_lift + 2.2
px0, px1 = esp_x0 - esp_clr, esp_x1 + esp_clr                 # -22.25 .. -3.85
py0, py1 = esp_y0 - esp_clr, esp_y1 + 0.70
# The wall shoulders stop the PCB. Clear the round inside corner up to
# the outside of the left guide, retaining 1.75 mm at the outer radius.
shell = shell.cut(box(2.5,4.1,body_h,-23.25,-24,floor))
for x in (px0 - 1.0, px1):
    # End guides only, leaving the wired GPIO rows open on both sides.
    for start,end in ((py0,py0+2),(py1-1.8,py1+1)):
        shell = shell.fuse(box(1,end-start,seat_h,x,start,floor))
# Split the far stop around the round mic collar.
for left, right in ((px0-1,-18.05),(-8.05,px1+1)):
    shell = shell.fuse(box(right-left,1,seat_h,left,py1,floor))
# Maintain 0.50 under edge joints and 0.30 under the power wires.
trench_z = esp_c.z - 2.0
for x,y,w,d in ((-16.35,-24,6.6,27.4), (-19.5,-24,12.9,6.3),
                (-22.25,-24,2.9,24.4), (-6.75,-24,2.9,24.4),
                (-24.0,-21.8,2.0,20.2), (-4.05,-21.8,2.35,20.2)):
    shell = shell.cut(box(w,d,floor-trench_z,x,y,trench_z))
# Both front steps join the wall directly, outside the port and
# immediately inboard of the solder rows at the PCB corners.
for x in (esp_x0+2.6, esp_x1-3.4):
    shell = shell.fuse(box(.8,1.6,esp_c.z-trench_z,x,py0,trench_z))
for x in (esp_x0+2.8, esp_x1-4.2):
    shell = shell.fuse(box(1.4,2.1,esp_lift,x,py1-2.1,floor))

# Switch strip: open channel behind the board, retained at both edges.
board_w, board_h, board_t = 24.6, 8.8, 1.6
board_x0, board_y0, board_z0 = tact_x[1]-board_w/2, tact_y0-board_t, tact_z-board_h/2
board_top = board_z0 + board_h
car_x0, car_x1 = board_x0-1.45, board_x0+board_w+1.45
back_y, back_face = 13.25, 14.05
# Set the partition end back 0.2 to maintain a 1 mm gap to the mic collar.
shell = shell.fuse(box(car_x1-car_x0-.2,.8,board_top-floor,car_x0+.2,back_y,floor))
shell = shell.fuse(box(car_x1-car_x0,tact_y0-back_face,board_z0-floor,car_x0,back_face,floor))
for x in (car_x0,car_x1-1.2):
    side = box(1.2,tact_y0-back_face,board_top-floor,x,back_face,floor)
    if x == car_x0:
        # Open-top exit for the solder-side harness, toward the ESP.
        side = side.cut(box(1.6,2.0,7,x-.2,back_face,4.65))
    shell = shell.fuse(side)
# A shallow continuous edge stops the bottom of the PCB below the pins.
strip_stop = board_y0 - .15
shell = shell.fuse(box(board_w+.5, .9, .35, board_x0-.25, strip_stop-.9, board_z0))


def prism(vertices, direction):
    return Part.Face(Part.makePolygon(vertices + [vertices[0]])).extrude(direction)


# Flared roots beneath the switch bodies. The blade also stops the PCB
# moving forward. Keep its rear face clear of the board during insertion.
for x in (2.9,11.9):
    profile = [Vector(x+dx,tact_y0+.15,z) for dx,z in
               [(-1.45,floor),(1.45,floor),(.8,3.5),(.8,11),(-.8,11),(-.8,3.5)]]
    shell = shell.fuse(prism(profile,Vector(0,3.25,0)))

# Tie both posts into the adjacent walls and relieve the skirt around the webs.
webs = [(-26,22.1,5.5,4.5),(21.5,21.1,4.5,5.5)]
corner_limit = rrect(52,51.6,body_h-floor,4,bz=floor)
for p in posts:
    shell = shell.fuse(Part.makeCylinder(post_r,body_h-floor,Vector(p.x,p.y,floor)))
for x,y,w,d in webs:
    shell = shell.fuse(box(w,d,body_h-floor,x,y,floor).common(corner_limit))

# Raised mic key. The feet straddle the mic drop path. The pressure
# pad comes off with the lid so the mic can be glued in from above.
key_x, key_z = -13.8, 8.0
key_left, key_right = -21.4, -8.8
key_bottom, key_height = 4.5, 7.0
for x in (-21.4,-10.3):
    shell = shell.fuse(box(1.5,1.35,3,x,18.55,floor))
for x in (-22.95,-8.55):
    shell = shell.fuse(box(1.3,2.45,9.9,x,17.95,floor))
# Tie the left lip into the screw post and buttress the right lip outside the cap sweep.
shell = shell.fuse(box(4.35,2.1,9.9,-22.95,19.75,floor))
shell = shell.fuse(box(3,.85,9.9,-10.25,19.75,floor))
shell = shell.fuse(box(1.75,2.1,9.9,-9,19.75,floor))
# cuts
cuts = []
for p, diameter in zip(posts, bore_d):
    # Leave the existing wall ties intact outside the stepped lid sockets.
    for radius, bottom in ((diameter/2, post_top-bore_depth),
                           (guide_r+fit_gap, post_top),
                           (shoulder_r+fit_gap, shoulder_z-fit_gap)):
        cuts.append(Part.makeCylinder(radius, body_h-bottom+.1, Vector(p.x,p.y,bottom)))
def port_section(depth):
    # The original 5 degree draft grows the radii and leaves straight lengths fixed.
    delta = depth * math.tan(math.radians(5))
    w,h = usb_w+2*delta, usb_h+2*delta
    blank = box(w,1,h,esp_c.x-w/2,rear_y-wall+depth,usb_z-h/2)
    rounded = blank.makeFillet(usb_r+delta,[e for e in blank.Edges if e.BoundBox.YLength>.99])
    return min(rounded.Faces,key=lambda f:f.CenterOfMass.y).OuterWire

cuts.append(Part.makeLoft([port_section(-.1),port_section(wall+.1)],True,True))
cuts.append(Part.makeCylinder(3.75,6,Vector(key_x,23.6,key_z),Vector(0,1,0)))
for tx in tact_x:
    cuts.append(Part.makeCylinder(3.6,seat_depth_side+.1,Vector(tx,front_y-.1,tact_z),Vector(0,1,0)))
    cuts.append(Part.makeCylinder(tact_dia / 2, 3 * wall,
                                  Vector(tx, front_y - wall, tact_z),
                                  Vector(0, 1, 0)))
# Centre X, pocket width, inner wall Y and recess depth. The short
# catch sits between the rounded left corner and USB skirt relief.
snaps = ((-19.8,2.4,-24.,.5),(-1.4,8.,-24.65,.4),(10.,8.,-24.65,.4))
snap_z, snap_h = 8.4, 2.0
for sx,width,face_y,depth in snaps:
    cuts.append(box(width,depth+.2,snap_h,sx-width/2,face_y-depth,snap_z-snap_h/2))
# Long -X edge between the USB end and the microphone-side screw.
# The 8 mm pocket also fits entirely in the ESP fit-test section.
side_snap_y = -1.0
cuts.append(box(.7,8,snap_h,-25.5,side_snap_y-4,snap_z-snap_h/2))
for c in cuts:
    shell = shell.cut(c)
Body = add("Body", shell.removeSplitter())

# ---------------------------------------------------------------- lid
LID = body_h
lid = rrect(outer_x, outer_y, lid_t, outer_r, bz=LID)
lid = lid.fuse(rrect(cav_x - 2 * skirt_clear, cav_y - 2 * skirt_clear, skirt_h,
                     cavity_r - skirt_clear, bz=LID - skirt_h).cut(
    rrect(cav_x - 2 * skirt_clear - 2 * skirt_t, cav_y - 2 * skirt_clear - 2 * skirt_t,
          skirt_h, cavity_r - skirt_clear - skirt_t, bz=LID - skirt_h)))

# Limit vertical play without pressing on the switch strip or ESP envelope.
# The keeper limits lift. Its rear lip is relieved at all six solder
# columns. The common lead runs behind it, over the partition.
lid = lid.fuse(box(23,1.9,LID-board_top-.25,-4.1,board_y0-.4,board_top+.25))
for x in (*tact_x, 2.9, 11.9):
    lid = lid.fuse(box(1.8,.9,LID-9.5,x-.9,strip_stop-.9,9.5))
for x in (-20.5,-5.6):
    lid = lid.fuse(box(2.2,4.0,LID-button_top-.2,x-1.1,-8.8,button_top+.2))
for r in reset_xy:
    lid = lid.fuse(Part.makeCylinder(reset_boss_d / 2, boss_below,
                                     Vector(r.x, r.y, LID - boss_below)))
    lid = lid.fuse(Part.makeCylinder(reset_boss_d / 2, lid_t + boss_above,
                                     Vector(r.x, r.y, LID)))

# Remove only the skirt beside the pouch, including the rounded rear
# corner. Leave the top plate and a short continuous rim above the cell.
lcuts = [box(6, 40, 4.8, 21.5, -24, LID - skirt_h - 0.2)]
lcuts.append(box(usb_w+.6,4,3.1,esp_c.x-usb_w/2-.3,-26.2,6.8))
for x,y,w,d in webs:
    lcuts.append(box(w+.6,d+.6,skirt_h+.25,x-.3,y-.3,LID-skirt_h-.25))
# Clear the skirt before adding the stepped head seats.
for p in posts:
    lcuts.append(Part.makeCylinder(shoulder_r+fit_gap, skirt_h+.1,
                                   Vector(p.x,p.y,LID-skirt_h-.1)))
for r in reset_xy:
    lcuts.append(Part.makeCylinder(reset_hole_d / 2,
                                   boss_below + lid_t + boss_above + 2,
                                   Vector(r.x, r.y, LID - boss_below - 1)))
# clear the +Y skirt over the side-button span so the flanges don't foul it
lcuts.append(Part.makeBox(26.0, 3.0, skirt_h, Vector(-5.6, 23.0, LID - skirt_h)))
lcuts.append(box(10.2,3,skirt_h,key_x-5.1,23,LID-skirt_h))
# Central reaction rib between the solder rows, plus a keeper over the PCB.
lid = lid.fuse(box(3.4,2.85,7.5,key_x-1.7,15,5.5))
lid = lid.fuse(box(12.2,1.3,1.25,key_left+.2,18.15,11.75))
for c in lcuts:
    lid = lid.cut(c)
# A 2 mm counterbore consumes the full lid thickness. Carry the screw
# load through a wider shoulder below it, with the original guide lengths.
# Keep the existing body socket dimensions independent of the stronger sleeves.
lid_guide_r, lid_shoulder_r, lid_shoulder_z = 2.50, 3.38, 11.48
for i, p in enumerate(posts):
    start = guide_bottom[i]
    axis = Vector(p.x,p.y,start)
    lid = lid.fuse(Part.makeCylinder(lid_guide_r, LID-start, axis))
    shoulder = Part.makeCylinder(lid_shoulder_r, LID-lid_shoulder_z,
                                 Vector(p.x,p.y,lid_shoulder_z))
    if i == 0:
        # Keep the old tangent on the face beside the mic key PCB at full play.
        shoulder = shoulder.cut(box(8,1,2,p.x-4,p.y-shoulder_r-1,11.4))
    lid = lid.fuse(shoulder)
    lid = lid.cut(Part.makeCylinder(seat_r, seat_depth+.1,
                                    Vector(p.x,p.y,LID+lid_t-seat_depth)))
    if i == 0:
        passage = Part.makeCylinder(bore_d[i]/2, LID-start, axis)
    else:
        passage = Part.makeCone(bore_d[i]/2, 1.5975, LID-start, axis)
    lid = lid.cut(passage)
lid = lid.removeSplitter()
# Relieve the skirt over the pouch and extend the snap roots.
lid = lid.cut(box(27.3,1.4,4.6,-5.8,-23.6,7))
lid = lid.fuse(box(25.6,.8,6,-5.6,-24.4,7))
# Clear both PCB shoulders under the skirt, including the left corner.
lid = lid.cut(box(19.25,5.2,1.55,-22.7,-26.2,6))
# snap nubs: proud of the skirt by clearance + depth, 0.1 clearance per edge
for sx,width,face_y,depth in snaps:
    # Leave 0.10–0.15 mm behind each catch in the existing recesses.
    reach = skirt_clear + min(.35, depth-.10)
    if depth < .45:
        # Allow inward flex even with the pouch shifted toward the USB wall.
        lid = lid.cut(box(width+.2,.2,4.05,sx-width/2-.1,-23.68,6.99))
    y = face_y + skirt_clear
    z = snap_z - .8
    face = [Vector(sx-width/2+.1, yy, zz) for yy,zz in
            [(y,z),(y-reach,z+.75),(y-reach,z+1.75),(y,z+1.75)]]
    lid = lid.fuse(prism(face,Vector(width-.2,0,0)))
# Outward ramp on the long skirt, identical engagement to the end catches.
side_root = -cav_x/2 + skirt_clear
z = snap_z - .8
face = [Vector(side_root+dx,side_snap_y-3.9,z+dz) for dx,dz in
        [(0,0),(-.60,.75),(-.60,1.75),(0,1.75)]]
lid = lid.fuse(prism(face,Vector(0,7.8,0)))
# Short locating lands near the roof reduce play without loading the pouch.
for y in (-17.,7.):
    for x in (-24.88,24.58):
        lid = lid.fuse(box(.30,6,1.35,x,y,11.65))
Lid = add("Lid", lid.removeSplitter())

# ---------------------------------------------------------------- reset plunger
def make_plunger(origin):
    """Retained Ø7.2 flange, 1.4 proud cap and 0.30 free travel."""
    p = Part.makeCylinder(plunger_pin_d / 2, pin_len,
                          Vector(origin.x, origin.y, pin_bottom))
    p = p.fuse(Part.makeCylinder(flange_d / 2, flange_t,
                                 Vector(origin.x, origin.y, flange_bottom)))
    p = p.fuse(Part.makeCylinder(shaft_d / 2, shaft_len,
                                 Vector(origin.x, origin.y, flange_top)))
    return p


plungers = []
for i, r in enumerate(reset_xy):
    plungers.append(add(f"ResetPlunger{i + 1}", make_plunger(r)))

# ---------------------------------------------------------------- side buttons
def make_side_button(cx):
    """Captive mushroom cap: flange inside the cavity against the wall face,
    stem through the Ø4.6 hole and proud of the outside face.  Pressing the
    proud stem pushes the flange onto the tact actuator."""
    flange = Part.makeCylinder(sb_flange_d / 2, sb_flange_t,
                               Vector(cx, cap_y+seat_depth_side, tact_z), Vector(0, 1, 0))
    stem = Part.makeCylinder(sb_stem_d / 2, sb_proud + wall-seat_depth_side,
                             Vector(cx, front_y+seat_depth_side, tact_z), Vector(0, 1, 0))
    return flange.fuse(stem)


side_buttons = []
for i, cx in enumerate(tact_x):
    side_buttons.append(add(f"SideButton{i + 1}", make_side_button(cx)))

# Wider captive key with a shallow spherical thumb dish, printed flange down.
axis = Vector(0,1,0)
key = Part.makeCylinder(4.4,.8,Vector(key_x,cap_y,key_z),axis)
key = key.fuse(Part.makeCylinder(3.5,4,Vector(key_x,front_y,key_z),axis))
key = key.cut(Part.makeSphere(8,Vector(key_x,37.1,key_z)))
MicButton = add("MicButton",key)
# The mic key keeps its independent 5 mm switch and original board position.
key_board = box(key_right-key_left,board_t,key_height,key_left,18.0,key_bottom)
key_face = Part.makePlane(key_right-key_left,key_height)
for dx in (-3.25,3.25):
    for dz in (-2.25,2.25):
        key_board = key_board.cut(Part.makeCylinder(.65,2,Vector(key_x+dx,17.8,key_z+dz),axis))
        key_face = key_face.cut(Part.makeCylinder(.65,2,Vector(key_x+dx-key_left,key_z+dz-key_bottom,-1)))
MicBoard = add("MicBoard",key_board)
key_template = add("MicBoard_Template",key_face)
add("Env_key",box(6,5,6,key_x-3,19.6,key_z-3))

# ---------------------------------------------------------------- tact board
# Drill template. Wiring stays on the solder side and exits over the left wall.
board = box(board_w, board_t, board_h, board_x0, board_y0, board_z0)
pin_hole_d = 1.3
pin_dx, pin_dz = 2.25, 3.25                    # 4.5 x 6.5 pin pattern
for cx in tact_x:
    for dx in (-pin_dx, pin_dx):
        for dz in (-pin_dz, pin_dz):
            board = board.cut(Part.makeCylinder(pin_hole_d / 2, board_t + 0.4,
                              Vector(cx + dx, board_y0 - 0.2, tact_z + dz), Vector(0, 1, 0)))
TactBoard = add("TactBoard", board)

# 2-D cutting template in the XY plane (same outline + holes) for DXF export
tface = Part.makePlane(board_w, board_h)
for cx in tact_x:
    for dx in (-pin_dx, pin_dx):
        for dz in (-pin_dz, pin_dz):
            tface = tface.cut(Part.makeCylinder(pin_hole_d / 2, 2.0,
                              Vector(cx + dx - board_x0, tact_z + dz - board_z0, -1.0)))
TactBoardTemplate = add("TactBoard_Template", tface)

# ---------------------------------------------------------------- envelopes
add("Env_battery", Part.makeBox(*batt, Vector(batt_c.x - batt[0] / 2,
                                              batt_c.y - batt[1] / 2, floor)))
add("Env_esp", Part.makeBox(*esp, Vector(esp_c.x - esp[0] / 2,
                                         esp_c.y - esp[1] / 2, esp_c.z)))
# Conservative continuous strips instead of relying on a precise pin pitch.
for i,x in enumerate((esp_x0, esp_x1-2.4),1):
    add(f"Env_solder{i}",box(2.4,esp[1],1.5,x,esp_y0,esp_c.z-1.5))
# Estimated envelopes from the underside photo, not measured joint profiles.
add("Env_power_pads",box(10.8,4.5,1.7,-18.45,-23.5,esp_c.z-1.7))
add("Env_power_pair",box(4.6,21.6,1.7,-15.35,-19.0,esp_c.z-1.7))
add("Env_gpio_leads",box(1.8,16,1.7,-4.05,-20.0,esp_c.z-1.7))
# Assumed shell corner radius for the insertion and tolerance checks.
socket = box(9,2.1,3.26,esp_c.x-4.5,esp_y0-2.1,esp_c.z+1.0)
add("Env_usb",socket.makeFillet(.7,[e for e in socket.Edges if e.BoundBox.YLength>2]))
add("Env_mic", Part.makeCylinder(mic_d / 2, mic_pcb_t,
                                 Vector(mic_c.x, mic_c.y, seat_z)))
add("Env_mic_chip", Part.makeBox(mic_chip[0], mic_chip[1], mic_chip[2],
                                 Vector(mic_c.x - mic_chip[0] / 2,
                                        mic_c.y - mic_chip[1] / 2,
                                        seat_z + mic_pcb_t)))
for i, cx in enumerate(tact_x):
    add(f"Env_tact{i + 1}", box(tact_w,3.5,tact_h,cx-3,tact_y0,tact_z0).fuse(
        Part.makeCylinder(1.75,tact_d-3.5,Vector(cx,tact_y0+3.5,tact_z),axis)))

doc.recompute()

# ---------------------------------------------------------------- verification
print("== objects ==")
for n in ("Body", "Lid", "ResetPlunger1", "ResetPlunger2", "SideButton1",
          "SideButton2", "SideButton3", "TactBoard"):
    o = doc.getObject(n)
    if o is None:
        continue
    bb = o.Shape.BoundBox
    print(f"{n:14s} solids={len(o.Shape.Solids)} vol={o.Shape.Volume:9.1f} "
          f"valid={o.Shape.isValid()} bbox={bb.XLength:.1f}x{bb.YLength:.1f}x{bb.ZLength:.1f}")

print("== position asserts ==")
ok_pos = True
for i, cx in enumerate(tact_x):
    b = doc.getObject(f"SideButton{i + 1}").Shape.BoundBox
    ymax = b.YMax
    good = abs(b.YMin - cap_y-seat_depth_side) < 1e-6 and abs(ymax - (front_y + wall + sb_proud)) < 1e-6
    ok_pos &= good
    print(f"SideButton{i + 1}: flange_y={b.YMin:.3f} (want {cap_y+seat_depth_side}) "
          f"proud_tip_y={ymax:.3f} (want {front_y + wall + sb_proud}) {'OK' if good else 'BAD'}")
for i, r in enumerate(reset_xy):
    b = doc.getObject(f"ResetPlunger{i + 1}").Shape.BoundBox
    good = abs(b.ZMin - pin_bottom) < 1e-6 and abs(b.ZMax - (boss_top + 1.4)) < 1e-6
    ok_pos &= good
    print(f"ResetPlunger{i + 1}: z[{b.ZMin:.3f}..{b.ZMax:.3f}] "
          f"(want [{pin_bottom}..{boss_top + 1.4}]) {'OK' if good else 'BAD'}")
print("POSITIONS:", "OK" if ok_pos else "BAD")

print("== clashes ==")
solids = [o for o in doc.Objects if hasattr(o, "Shape") and o.Shape.Solids]
for obj in solids:
    if not obj.Shape.isValid() or len(obj.Shape.Solids) != 1:
        raise ValueError(f"{obj.Name} must be one valid solid")
for a, b in itertools.combinations(solids, 2):
    if a.Shape.common(b.Shape).Volume > 1e-6:
        raise ValueError(f"Interference: {a.Name} / {b.Name}")
if not ok_pos:
    raise ValueError("Incorrect button positions")
print("RESULT: ALL-FIT")

os.makedirs(os.path.join(OUT, "analysis", "phase3"), exist_ok=True)
os.makedirs(os.path.join(OUT, "Prints"), exist_ok=True)
exports = [(Body, "body"), (Lid, "lid"), (TactBoard, "tact_board")]
exports += [(MicButton,"mic_button"),(MicBoard,"mic_board")]
exports += [(o, f"reset_plunger_{i}") for i, o in enumerate(plungers, 1)]
exports += [(o, f"side_button_{i}") for i, o in enumerate(side_buttons, 1)]


def write_print(obj, shape, path):
    """Preserve assembly coordinates in CAD/STL. Seat each separate 3MF on Z=0."""
    printable = shape.copy()
    if obj in side_buttons or obj in (TactBoard, MicButton, MicBoard):
        printable.rotate(Vector(), Vector(1,0,0), 90)
    elif obj == Lid or obj in plungers:
        printable.rotate(Vector(), Vector(1,0,0), 180)
    bb = printable.BoundBox
    printable.translate(Vector(-bb.Center.x,-bb.Center.y,-bb.ZMin))
    mesh = MeshPart.meshFromShape(Shape=printable, LinearDeflection=.025,
                                  AngularDeflection=.12, Relative=False)
    mesh.write(path)


for obj, stem in exports:
    mesh = MeshPart.meshFromShape(Shape=obj.Shape, LinearDeflection=0.025,
                                  AngularDeflection=0.12, Relative=False)
    mesh.write(f"{OUT}/analysis/phase3/{stem}.stl")
    write_print(obj, obj.Shape, f"{OUT}/Prints/{NAME}-{obj.Name}.3mf")
import importDXF
importDXF.export([key_template], f"{OUT}/analysis/phase3/mic_board.dxf")
doc.removeObject(key_template.Name)
importDXF.export([TactBoardTemplate], f"{OUT}/analysis/phase3/tact_board.dxf")
print("DXF written: tact_board.dxf")
doc.removeObject(TactBoardTemplate.Name)   # template exists only to emit the DXF
doc.saveAs(f"{OUT}/{NAME}.FCStd")
print("SAVED", f"{OUT}/{NAME}.FCStd")

# Keep both screw locations so the keeper sees the production clamping height.
# Include both mic-key feet and the full lid pad. Keep the actual collar
# segment below the board to reproduce the clearance of the production body.
clip = box(56,18,20,-28,12.6,-1)
test_dir = os.path.join(OUT, "Prints", "SideButtonTest")
os.makedirs(test_dir,exist_ok=True)
test = App.newDocument("SideButtonTest")
for obj in [Body, Lid, MicBoard, MicButton, doc.getObject("Env_key"), *side_buttons, TactBoard, *[doc.getObject(f"Env_tact{i}") for i in (1,2,3)]]:
    part = test.addObject("Part::Feature", obj.Name)
    part.Shape = obj.Shape.common(clip).removeSplitter() if obj in (Body,Lid) else obj.Shape
    if len(part.Shape.Solids) != 1 or not part.Shape.isValid():
        raise ValueError("Invalid test part " + obj.Name)
    if obj.Name.startswith("Env_"):
        continue
    write_print(obj, part.Shape, f"{test_dir}/Test-{obj.Name}.3mf")
test.recompute()
test.saveAs(f"{test_dir}/SideButtonTest.FCStd")

# Exact cut through the production body and lid, including the near snap.
# The open cut end is held flush by hand for testing, without screws.
esp_clip = box(31.5,30.6,20,-28,-27,-1)
esp_dir = os.path.join(OUT,"Prints","ESP32Test")
os.makedirs(esp_dir,exist_ok=True)
coupon = App.newDocument("ESP32Test")
for obj in [Body,Lid,*plungers,*[doc.getObject(n) for n in
           ("Env_esp","Env_solder1","Env_solder2","Env_usb","Env_power_pads","Env_power_pair","Env_gpio_leads")]]:
    part = coupon.addObject("Part::Feature",obj.Name)
    part.Shape = obj.Shape.common(esp_clip).removeSplitter() if obj in (Body,Lid) else obj.Shape
    if not part.Shape.isValid() or len(part.Shape.Solids)!=1:
        raise ValueError("Invalid ESP32 coupon "+obj.Name)
    if not obj.Name.startswith("Env_"):
        write_print(obj,part.Shape,f"{esp_dir}/ESP32-{obj.Name}.3mf")
coupon.recompute()
coupon.saveAs(f"{esp_dir}/ESP32Test.FCStd")
