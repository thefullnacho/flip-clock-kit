// Tuny flip clock case, split into body + removable floor plate (magnets 4x2 mm)
part = "body";            // "body" or "plate"
FLOOR = -40.35;           // inner floor surface = cut plane
PAD = 2;                  // plate pad height above floor
MAG_D = 4.3; MAG_H = 2.2; // magnet pocket
B = 8;                    // boss / pad size
BOSS_H = 8;
X0 = -53.5; X1 = 52.5; Y = 37.8;  // cavity inner walls
CL = 0.3;                         // fit clearance
centers = [[X0+B/2, Y-B/2],[X0+B/2,-(Y-B/2)],[30, Y-B/2],[30,-(Y-B/2)]];

module case() import("case.stl", convexity=10);
module below() translate([-100,-100,-100]) cube([200,200,100+FLOOR]);
module rrect(x0,x1,y,r) hull() for (x=[x0+r,x1-r], s=[-1,1]) translate([x,s*(y-r)]) circle(r=r,$fn=32);

module bosses() for (c=centers) {
  // grow into the nearest walls by 0.6 so the union is solid
  dx = c[0] < 0 ? -0.6 : 0; dy = c[1] > 0 ? 0.6 : -0.6;
  translate([c[0]-B/2+min(dx,0), c[1]-B/2+min(dy,0), FLOOR+PAD]) cube([B+abs(dx), B+abs(dy), BOSS_H]);
}
module pockets(z0) for (c=centers) translate([c[0],c[1],z0]) cylinder(d=MAG_D, h=MAG_H, $fn=40);

if (part=="body") difference() {
  union() { case(); bosses(); }
  below();
  translate([0,0,-0.01]) pockets(FLOOR+PAD);              // open downward
} else difference() {
  union() {
    intersection() { case(); below(); }
    // locating lip, inset CL from the cavity walls
    translate([0,0,FLOOR-0.01]) linear_extrude(1.6+0.01) difference() {
      rrect(X0+CL, X1-CL, Y-CL, 2);
      rrect(X0+CL+1.2, X1-CL-1.2, Y-CL-1.2, 1);
    }
    for (c=centers) translate([c[0]-B/2+CL*(c[0]<0?1:0), c[1]-B/2-(c[1]>0?CL:-CL)*0, FLOOR-0.01])
      intersection() { cube([B, B, PAD+0.01]); translate([X0+CL-c[0]+B/2, -Y+CL-c[1]+B/2, 0]) cube([X1-X0-2*CL, 2*Y-2*CL, 10]); }
  }
  translate([0,0,0.01]) pockets(FLOOR+PAD-MAG_H);         // open upward
}
