// UPGRADE enclosure. mm. Front at y=0; PCB horizontal, x=4..94 y=4..74.
// Each part is exported flat on the print bed. Fit prototype, not measured CAD.
part="front";
W=98; D=78; H=84; t=2.4; pcb_z=14.4; pcb_t=1.6;
// Front window and joystick centers estimated from hole coordinates and photos.
sx=72; sz=41; sw=30; sh=39; jx=19; jz=33; jd=28;
uy=42; uz=21; uw=14; uh=10;
// 3 mm clearance holes; use M3 bolts and nuts or glue at joints if needed.
module hole(x,y,d=3.4){translate([x,y,-1]) cylinder(h=20,d=d,$fn=40);}
module panel(a,b){cube([a,b,t]);}
// Corner mounting blocks on base, outside PCB footprint at side edges.
// Four edge ledges at rear/front corners, no assumed PCB mounting hole alignment.
module base(){union(){panel(W,D);
 for(x=[2.4, W-7.4]) for(y=[4, D-12]) translate([x,y,t]) cube([5,8,12]);
 // rear support shelf, short contact on board edge only
 for(x=[12,70]) translate([x,D-7,t]) cube([9,4,12]);
 // rear and side locating stops, above board surface
 for(x=[2.4,W-3.5]) for(y=[4,D-12]) translate([x,y,pcb_z]) cube([1.1,8,4]);
 for(x=[12,70]) translate([x,D-3.5,pcb_z]) cube([9,1.1,4]);
 // corner joining brackets with horizontal pilot holes via separate wall screws or adhesive

}}
// Walls: full front/rear width, side panels fit between. All flat as printed.
module front(){difference(){panel(W,H-2*t);
 translate([sx-sw/2,sz-t-sh/2,-1]) cube([sw,sh,t+2]);
 hole(jx,jz-t,jd);
}}
module back(){panel(W,H-2*t);}
module left(){difference(){panel(D-2*t,H-2*t);translate([uy-t-uw/2,uz-t-uh/2,-1])cube([uw,uh,t+2]);}}
module right(){panel(D-2*t,H-2*t);}
module top(){difference(){panel(W,D);hole(49,22,5.2);}}
// Small independent corner angle brackets, glue to panels or drill for screws.
module bracket(){union(){cube([12,3,15]);cube([3,12,15]);}}
if(part=="base")base();
if(part=="front")front();
if(part=="back")back();
if(part=="left")left();
if(part=="right")right();
if(part=="top")top();
if(part=="brackets")for(i=[0:7])translate([(i%4)*16,floor(i/4)*16,0])bracket();
// Optional 1mm front fit coupon to check openings before full print.
if(part=="fit_test")intersection(){front();cube([W,H,1]);}

// Four optional retaining clips; attach vertical leg to side wall after fitting PCB.
if(part=="retainers") for(i=[0:3])translate([i*12,0,0])union(){cube([8,8,2]);cube([2.4,8,10]);}
