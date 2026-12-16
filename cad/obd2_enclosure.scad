// XC70 live-data dongle: enclosure v3 (parametric OpenSCAD)
// v3 changes:
//  - Boards turned 90 deg: the box is WIDER than it is deep, so it sticks out less from the port.
//  - OBD2 plug drawn to the photos: body 40 (bottom) / 34 (top) x 17, a groove behind it,
//    then a thin back lip (rim) with right-angle pins. The box wall sits IN the groove,
//    so the lip is inside and the body sticks out only obd_out_len.
//  - KF301 replaced by a 4-pin 5.08 mm panel-mount pluggable header (40 x 15 flange, 2 screw
//    holes, M2.5 inserts for the mating plug's screws). Flange outside the +Y wall, body
//    through a cutout.
//  - Lid on TOP: its back edge slides into a slot in the back wall; only 2 screws, at the plug end.
//  - All screws are M2.5 into brass heat-set inserts (M2.5, 3.5 OD x 4 long, 3.6 mm holes).
//  - The shelf has 4 printed legs (standoffs built in). One M2.5 x 12 pan head per corner goes
//    down through the shelf, its leg and the ESP32 into a heat-set insert in a blind floor boss,
//    clamping both boards. No loose standoffs, no holes in the bottom.
//  - USB-C hole in the -Y wall placed from the ESP32 model, recessed outside so the cable seats.
// Units mm. MEASURE = not confirmed yet, caliper it.

part = "assembly"; // box | lid | shelf | fit_test | assembly | open | obd2 | esp32 | sn65hvd230 | buck | header | lid_inplace | shelf_inplace
comp_dir = "components/";

/* ---------- print / fit ---------- */
clr = 0.25; wall = 2.0; floor_t = 2.0; lid_t = 2.0; $fn = 40;
corner_r = 2.5;    // outside vertical corner radius (keeps the 40 mm header flange on the flat)
edge_r = 1.2;      // fillet on the bottom edges of the box and the top edges of the lid
in_r = 1.0;        // inside vertical corner radius
back_wall = 4.0;   // thicker back (-X) wall holds the lid's back edge
hook_d = 2.0;      // how far the lid edge slides into the back wall
hook_cap = 1.2;    // wall above the lid edge

/* ---------- OBD2 plug (photos + seller drawing) ---------- */
obd_w = 40.0; obd_top_w = 34.0; obd_h = 17.0;
obd_out_len  = 24.0; // MEASURE front face to the groove (what sticks out of the box)
obd_chamf_h  = 4.0;  // MEASURE height of the angled top corners
obd_groove   = 2.0;  // MEASURE groove width between body and back lip (= wall at the slot)
obd_groove_d = 1.0;  // MEASURE how deep the groove cuts into the body
obd_rim_w    = 43.0; // MEASURE back lip width
obd_rim_h    = 20.0; // MEASURE back lip height
obd_rim_t    = 2.0;  // MEASURE back lip thickness
obd_rim_r    = 1.5;  // back lip corner radius
obd_rim_dz   = 0.5;  // lip sits this much higher than centred (photos: more lip above than below)
obd_pins     = 9.0;  // right-angle pins behind the lip

/* ---------- ESP32 30-pin USB-C (from esp32.stl) ---------- */
esp_l = 51.74; esp_w = 25.6; pcb_t = 1.6;
usb_over = 1.2; usb_h = 3.2; usb_cx = 12.8;
esp_holes = [[2.5,2.5],[esp_l-2.5,2.5],[2.5,esp_w-2.5],[esp_l-2.5,esp_w-2.5]]; // MEASURE [along, across]
boss_h = 4.0; boss_d = 7.0; m3_clear = 2.9;   // (M2.5 clearance; name kept)
insert_d = 3.5; insert_l = 4.0;   // M2.5 heat-set insert (blind hole, no hole in the bottom)
boss_hole_d = 3.6;                 // hole for the insert
stud_l = 6.0;                      // depth reserved below the PCB top for the screw (insert zone)
standoff_h = 5.0;                  // printed shelf legs: ESP32 top to shelf underside
leg_d = 5.0;                       // leg outer diameter (keep clear of parts near the ESP32 holes)
shelf_t = 2.0;
shelf_screw_l = 12.0;              // M2.5 x 12 pan head: shelf + leg + ESP32 + ~3.4 into the insert

/* ---------- USB-C hole ---------- */
usb_gap = 0.3; usb_hole_w = 9.5; usb_hole_h = 3.8;
usb_rec_w = 12.8; usb_rec_h = 7.2; usb_lip = 0.8;

/* ---------- panel-mount header, 4-pin 5.08 (listing photo) ---------- */
hdr_fl_l = 40.0; hdr_fl_h = 15.0;   // flange (listing)
hdr_fl_t = 6.0;                     // MEASURE flange thickness
hdr_body_w = 20.0;                  // body behind the flange (listing)
hdr_body_h = 10.0;                  // MEASURE
hdr_body_d = 7.0;                   // MEASURE how far the body sits behind the flange
hdr_trim   = 3.0;                   // pins cut to this length; wires soldered on and led straight up
hdr_wire_room = 2.0;                // room for the soldered wire + heat-shrink turning upward
hdr_hole_d = 2.9; hdr_hole_in = 5.0;  // flange holes: dia, centre from each end (listing: ~5)
hdr_cut_w = hdr_body_w + 0.6; hdr_cut_h = hdr_body_h + 0.6;
hdr_boss_l = 5.0;                   // insert bosses behind the +Y wall for the flange screws
hdr_reserve = hdr_body_d + hdr_trim + hdr_wire_room;   // inside room kept clear at the +Y wall

/* ---------- layout (X = plug axis, Y = width) ---------- */
in_w = usb_gap + usb_over + esp_l + hdr_reserve;
esp_x0 = back_wall + 0.5;
esp_y0 = wall + usb_gap + usb_over;
rib_x  = esp_x0 + esp_w + obd_pins;
in_l   = rib_x + 2.0 + obd_rim_t + 2*clr - back_wall;
in_h   = 21.0;
out_l = in_l + back_wall + wall; out_w = in_w + 2*wall; out_h = floor_t + in_h;
obd_cy = wall + in_w/2;
rim_z0 = floor_t + clr;
obd_z0 = rim_z0 + (obd_rim_h - obd_h)/2 - obd_rim_dz;
pcb_z  = floor_t + boss_h;
usb_cz = pcb_z + pcb_t + usb_h/2;
shelf_z = pcb_z + pcb_t + standoff_h;
shelf_top = shelf_z + shelf_t;
hdr_cx = out_l/2;                   // header centred on the side wall
hdr_cz = out_h/2 + 1;               // header centre height
post_d = 7;
posts = [[out_l-wall-post_d/2-0.5, wall+post_d/2], [out_l-wall-post_d/2-0.5, out_w-wall-post_d/2]]; // the only 2 screws, plug end

assert(hdr_fl_l <= out_l, "header flange longer than the box side");
echo(str("OUTER (box) depth x width x height = ", out_l, " x ", out_w, " x ", out_h+lid_t,
         "   plug sticks out ", obd_out_len, "   total depth with plug ", out_l+obd_out_len));

/* ---------- helpers ---------- */
// rounded block: vertical corners radius r, bottom edges radius rb, top edges radius rt
module rblock(l,w,h,r,rb=0,rt=0){
  hull() for(x=[r,l-r], y=[r,w-r]) translate([x,y,0]) {
    if(rb>0) rotate_extrude($fn=48) hull(){ translate([r-rb,rb]) circle(rb, $fn=24); square([0.01,2*rb]); } else cylinder(r=r,h=0.01,$fn=48);
    if(rt>0) translate([0,0,h-2*rt]) rotate_extrude($fn=48) hull(){ translate([r-rt,rt]) circle(rt, $fn=24); square([0.01,2*rt]); } else translate([0,0,h-0.01]) cylinder(r=r,h=0.01,$fn=48);
  }
}
module stadium_y(w,h,d){ r=h/2; hull() for(x=[-w/2+r,w/2-r]) translate([x,0,0]) rotate([-90,0,0]) cylinder(r=r,h=d); }
module obd_profile(d, grow=0){ // YZ section, bottom at z=0, centred on y=0, extruded +X
  w=obd_w+2*grow; t=obd_top_w+2*grow; h=obd_h+grow; c=obd_chamf_h;
  rotate([90,0,90]) linear_extrude(d) polygon([[-w/2,-grow],[w/2,-grow],[w/2,h-c],[t/2,h],[-t/2,h],[-w/2,h-c]]);
}
module rrect_x(w,h,r,d){ hull() for(y=[r,w-r], z=[r,h-r]) translate([0,y,z]) rotate([0,90,0]) cylinder(r=r,h=d); }
function eh(h) = [esp_x0 + h[1], esp_y0 + h[0]];

/* ---------- box ---------- */
module box(){
  difference(){
    union(){
      difference(){ rblock(out_l,out_w,out_h,corner_r,edge_r,0); translate([back_wall,wall,floor_t]) rblock(in_l,in_w,in_h+1,in_r); }
      intersection(){ rblock(out_l,out_w,out_h+lid_t+clr+hook_cap,corner_r,edge_r,0.8); cube([back_wall, out_w, out_h+lid_t+clr+hook_cap]); } // raised back wall with the lid slot
      for(h=esp_holes) translate([eh(h)[0], eh(h)[1], 0]) cylinder(d=boss_d, h=pcb_z);
      // lip-capture ribs (sides) and floor rib
      for(s=[-1,1]) translate([rib_x, s<0 ? obd_cy-obd_rim_w/2-clr-1 : obd_cy+obd_w/2-4, floor_t])
        cube([2, obd_rim_w/2-obd_w/2+clr+1+4, in_h]);
      translate([rib_x, obd_cy-obd_rim_w/2, floor_t]) cube([2, obd_rim_w, obd_z0-floor_t-0.5]);
      for(p=posts) translate([p[0],p[1],0]) cylinder(d=post_d, h=out_h);
      // corner blocks: tie each side rib, its lid post, the side wall and the plug-face wall together
      // (they stop 0.55 mm short of the plug's back lip, so the lip pocket is unchanged)
      translate([rib_x, wall-0.5, floor_t]) cube([out_l-wall+0.5-rib_x, obd_cy-obd_rim_w/2-clr-0.3-(wall-0.5), in_h]);
      translate([rib_x, obd_cy+obd_rim_w/2+clr+0.3, floor_t]) cube([out_l-wall+0.5-rib_x, out_w-wall+0.5-(obd_cy+obd_rim_w/2+clr+0.3), in_h]);
      for(s=[-1,1]) translate([hdr_cx+s*(hdr_fl_l/2-hdr_hole_in), out_w-wall-hdr_boss_l+0.01, hdr_cz]) rotate([-90,0,0]) cylinder(d=6.5, h=hdr_boss_l); // header insert bosses
    }
    // OBD2 U-slot, open to the top; wall here sits in the plug's groove
    translate([out_l-wall-1, obd_cy-obd_w/2+obd_groove_d-clr, obd_z0+obd_groove_d-clr]) cube([wall+2, obd_w-2*obd_groove_d+2*clr, out_h]);
    if(obd_groove < wall) translate([out_l-wall+obd_groove, obd_cy-obd_rim_w/2-1, rim_z0-0.5]) cube([wall, obd_rim_w+2, out_h]);
    // USB-C hole + outside recess (-Y wall)
    translate([esp_x0+usb_cx, -1, usb_cz]) stadium_y(usb_hole_w, usb_hole_h, wall+2);
    translate([esp_x0+usb_cx, -1, usb_cz]) stadium_y(usb_rec_w, usb_rec_h, wall-usb_lip+1);
    // header cutout + 2 screw holes (+Y wall)
    translate([hdr_cx-hdr_cut_w/2, out_w-wall-1, hdr_cz-hdr_cut_h/2]) cube([hdr_cut_w, wall+2, hdr_cut_h]);
    for(s=[-1,1]) translate([hdr_cx+s*(hdr_fl_l/2-hdr_hole_in), out_w-wall-hdr_boss_l-1+0.8, hdr_cz]) rotate([-90,0,0]) cylinder(d=boss_hole_d, h=wall+hdr_boss_l+2); // insert holes (pressed in from outside)
    // blind holes for the heat-set inserts (floor stays solid underneath)
    for(h=esp_holes) translate([eh(h)[0], eh(h)[1], pcb_z-(stud_l-pcb_t)-0.6]) cylinder(d=boss_hole_d, h=stud_l+1);
    // lid screw insert holes
    for(p=posts) translate([p[0],p[1],out_h-7.5]) cylinder(d=boss_hole_d, h=8.5);   // 1.5 mm past an M2.5x8 csk tip
    // slot the lid's back edge slides into
    translate([back_wall-hook_d-clr, wall-0.01, out_h-0.01]) cube([hook_d+clr+1, in_w+0.02, lid_t+clr+0.01]);
  }
}

/* ---------- lid (in place; "lid" part flips it for printing) ---------- */
module lid(){
  difference(){
    union(){
      intersection(){ translate([0,0,out_h]) rblock(out_l,out_w,lid_t,corner_r,0,1.0); translate([back_wall+clr, 0, out_h]) cube([out_l-back_wall-clr, out_w, lid_t]); }
      translate([back_wall-hook_d, wall+clr, out_h]) cube([hook_d+clr+0.01, in_w-2*clr, lid_t]); // tongue
      difference(){ // locating lip on -X, +Y, -Y walls
        translate([back_wall+clr+3, wall+clr, out_h-2]) cube([rib_x-back_wall-post_d-3, in_w-2*clr, 2]);
        translate([back_wall, wall+clr+1.2, out_h-2.1]) cube([rib_x, in_w-2*clr-2.4, 2.2]);
      }
      difference(){ // slot filler, shaped to the plug's chamfered top (in the groove)
        translate([out_l-wall, obd_cy-obd_w/2+obd_groove_d, obd_z0+obd_groove_d+1]) cube([wall, obd_w-2*obd_groove_d, out_h-obd_z0-obd_groove_d-1]);
        translate([out_l-wall-1, obd_cy, obd_z0+obd_groove_d]) obd_profile(wall+2, clr-obd_groove_d);
      }
      // presses on the top of the back lip
      translate([rib_x+2+clr, obd_cy-obd_rim_w/2, rim_z0+obd_rim_h+0.1]) cube([obd_rim_t, obd_rim_w, out_h-(rim_z0+obd_rim_h+0.1)]);
    }
    for(p=posts) translate([p[0],p[1],out_h-1]) { cylinder(d=2.9, h=lid_t+2); translate([0,0,1+lid_t-1.4]) cylinder(d1=2.9, d2=5.4, h=1.41); }
  }
}

/* ---------- shelf ---------- */
module shelf(){ // z=0 is the shelf underside; legs hang down onto the ESP32
  difference(){
    union(){
      translate([esp_x0, esp_y0, 0]) rblock(esp_w, esp_l, shelf_t, 1.5);
      for(h=esp_holes) translate([eh(h)[0], eh(h)[1], -standoff_h]) cylinder(d=leg_d, h=standoff_h+0.01);
    }
    for(h=esp_holes) translate([eh(h)[0], eh(h)[1], -standoff_h-1]) cylinder(d=m3_clear, h=standoff_h+shelf_t+2);
    for(y=[8, 20, 32, 44]) for(x=[2.5, esp_w-2.5]) translate([esp_x0+x-1, esp_y0+y, -1]) cube([2,3.5,5]); // zip-tie slots
  }
}

/* ---------- components (preview only) ---------- */
module clip(){ intersection(){ children(); translate([-100,-100,0]) cube([300,300,100]); } }
module esp32(){ translate([esp_x0, esp_y0+esp_l, pcb_z]) rotate([0,0,-90]) clip() import(str(comp_dir,"esp32.stl")); }
module sn65(){  translate([esp_x0+(esp_w-17)/2, esp_y0+4, shelf_top+0.01]) clip() import(str(comp_dir,"sn65hvd230.stl")); }
module buck(){  translate([esp_x0+(esp_w-12.2)/2, esp_y0+23+17.5, shelf_top+0.01]) rotate([0,0,-90]) import(str(comp_dir,"buck.stl")); } // pads point +Y
module obd2(){
  gx = out_l-wall;                                   // groove starts at the wall's inner face
  translate([gx+obd_groove, obd_cy, obd_z0]) obd_profile(obd_out_len, 0);                       // body
  translate([gx, obd_cy, obd_z0+obd_groove_d]) obd_profile(obd_groove, -obd_groove_d);           // groove core
  translate([gx-obd_rim_t, obd_cy-obd_rim_w/2, rim_z0]) rrect_x(obd_rim_w, obd_rim_h, obd_rim_r, obd_rim_t); // back lip
  for(i=[0:7], r=[0,1]) translate([gx-obd_rim_t-obd_pins+r*3, obd_cy-17.5+i*5, obd_z0+5+r*5]) {
    cube([obd_pins-r*3,1.2,0.8]); cube([0.8,1.2,8-r*3]); }
}
module header(){ // flange outside the +Y wall, plug mated
  y0 = out_w;
  difference(){
    translate([hdr_cx-hdr_fl_l/2, y0, hdr_cz-hdr_fl_h/2]) cube([hdr_fl_l, hdr_fl_t, hdr_fl_h]);
    for(s=[-1,1]) translate([hdr_cx+s*(hdr_fl_l/2-hdr_hole_in), y0-1, hdr_cz]) rotate([-90,0,0]) cylinder(d=hdr_hole_d, h=hdr_fl_t+2);
    translate([hdr_cx-10, y0+hdr_fl_t-4, hdr_cz-4.5]) cube([20, 5, 9]);   // socket the screw plug goes into
  }
  translate([hdr_cx-hdr_body_w/2, y0-wall-hdr_body_d, hdr_cz-hdr_body_h/2]) cube([hdr_body_w, hdr_body_d+wall, hdr_body_h]);
  for(i=[0:3]) translate([hdr_cx-7.62+i*5.08, y0-wall-hdr_body_d, hdr_cz]) {
    translate([-0.4,-hdr_trim,-0.5]) cube([0.8, hdr_trim+0.01, 1]);                                        // pin cut to 3 mm
    translate([0,-hdr_trim+1.2,0]) rotate([90,0,0]) cylinder(d=2.4, h=1.0+0.8);                           // heat-shrink over the joint
    translate([0,-hdr_trim-0.6,0]) cylinder(d=1.6, h=6);                                                  // wire turning up
  }
  // the mating screw plug is not drawn
}
// hardware (all M2.5), split into groups so the 3D viewer can explode each one
module hw_board_inserts(){ for(h=esp_holes) translate([eh(h)[0], eh(h)[1], pcb_z-insert_l]) difference(){ cylinder(d=insert_d, h=insert_l); translate([0,0,-1]) cylinder(d=2.2,h=insert_l+2); } }
module hw_shelf_screws(){ for(h=esp_holes) translate([eh(h)[0], eh(h)[1], 0]) {
  translate([0,0,shelf_top]) cylinder(d=4.5, h=1.7);
  translate([0,0,shelf_top-shelf_screw_l]) cylinder(d=2.4, h=shelf_screw_l); } }
module hw_lid_inserts(){ for(p=posts) translate([p[0],p[1],out_h-5]) cylinder(d=insert_d, h=insert_l); }
module hw_lid_screws(){ for(p=posts) translate([p[0],p[1],0]) { translate([0,0,out_h+lid_t-1.4]) cylinder(d1=2.5, d2=5.0, h=1.4); translate([0,0,out_h+lid_t-8]) cylinder(d=2.4, h=8); } }
module hw_hdr_inserts(){ for(s=[-1,1]) translate([hdr_cx+s*(hdr_fl_l/2-hdr_hole_in), out_w-wall-hdr_boss_l+1, hdr_cz]) rotate([-90,0,0]) cylinder(d=insert_d, h=insert_l); }
module hw_hdr_screws(){ for(s=[-1,1]) translate([hdr_cx+s*(hdr_fl_l/2-hdr_hole_in), 0, hdr_cz]) {
  translate([0,out_w-wall-hdr_boss_l+1.5,0]) rotate([-90,0,0]) cylinder(d=2.4, h=wall+hdr_boss_l+hdr_fl_t-1.5);   // M2.5 x 10
  translate([0,out_w+hdr_fl_t,0]) rotate([-90,0,0]) cylinder(d=4.5, h=1.7); } }
module hardware(){
  color("#c9a14a") { hw_board_inserts(); hw_lid_inserts(); hw_hdr_inserts(); }
  color("#b8bcc2") { hw_shelf_screws(); hw_lid_screws(); hw_hdr_screws(); }
}
module shelf_placed(){ translate([0,0,shelf_z]) shelf(); }

/* ---------- fit test: plug end + USB-C wall + header wall ---------- */
module fit_test(){
  intersection(){ box(); translate([rib_x-1,-1,-1]) cube([out_l,out_w+2,out_h+2]); }
  translate([0,-12,0]) intersection(){ box(); translate([wall,-1,-1]) cube([rib_x-wall-1.5,wall+1,out_h+2]); }
  translate([0,12,0]) intersection(){ box(); translate([wall,out_w-wall,-1]) cube([rib_x-wall-1.5,wall+1,out_h+2]); }
}

if(part=="box") box();
else if(part=="lid") translate([0,0,out_h+lid_t]) mirror([0,0,1]) lid();
else if(part=="shelf") translate([0,0,shelf_t]) mirror([0,0,1]) shelf();  // printed top-down, legs up
else if(part=="fit_test") fit_test();
else if(part=="obd2") obd2();
else if(part=="esp32") esp32();
else if(part=="sn65hvd230") sn65();
else if(part=="buck") buck();
else if(part=="header") header();
else if(part=="lid_inplace") lid();
else if(part=="section") intersection(){ union(){ color("#6b6157") box(); color("#8f8578") lid(); } translate([-10,30,-5]) cube([100,6,50]); }
else if(part=="shelf_inplace") shelf_placed();
else if(part=="hardware") hardware();
else if(part=="hw_board_inserts") hw_board_inserts();
else if(part=="hw_shelf_screws") hw_shelf_screws();
else if(part=="hw_lid_inserts") hw_lid_inserts();
else if(part=="hw_lid_screws") hw_lid_screws();
else if(part=="hw_hdr_inserts") hw_hdr_inserts();
else if(part=="hw_hdr_screws") hw_hdr_screws();
else if(part=="open") { hardware(); color("#6b6157") box(); color("#a39785") shelf_placed(); color("#e07b39") esp32(); color("#5b8cc4") sn65(); color("#6fae6f") buck(); color("#3f8a46") header(); color("#8a8075") obd2(); }
else { hardware(); color("#6b6157",.35) box(); color("#8f8578",.3) lid(); color("#a39785") shelf_placed();
       color("#e07b39") esp32(); color("#5b8cc4") sn65(); color("#6fae6f") buck(); color("#3f8a46") header(); color("#8a8075") obd2(); }
