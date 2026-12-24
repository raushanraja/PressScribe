// Captive cap for the already printed Phase 3 case. Units in mm.
// Slot opens toward the removed lid. Print flange down.
$fn=96;
variant=1; // 1, 2, 3 dots on the outer face
depth=[2.30,2.60,2.90][variant-1];
difference(){
    union(){
        cylinder(d=8.8,h=0.8);
        cylinder(d=7,h=4.55);
        translate([0,0,4.55]) cylinder(d1=7,d2=6.4,h=0.30);
    }
    translate([0,0,-0.1]) cylinder(d=4.6,h=depth+0.1);
    translate([-2.3,0,-0.1]) cube([4.6,5,depth+0.1]);
    for (i=[1:variant])
        translate([(i-(variant+1)/2)*1.65,0,4.55]) cylinder(d=1.05,h=0.5,$fn=32);
}
