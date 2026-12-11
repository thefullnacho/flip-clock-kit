# Case split

`split.scad` cuts Tuny's case (MakerWorld 976040, UPDATED SIZE profile) into a body and a removable floor plate, held by four 4x2 mm magnets. The empty space under the mechanism becomes the electronics bay, and the boards ride on the plate.

Tuny's mesh isn't in this repo (MakerWorld's license doesn't allow redistribution). To rebuild: export the case from the 3MF as `case.stl` next to `split.scad`, then

    openscad -o body.stl  -D 'part="body"'  split.scad
    openscad -o plate.stl -D 'part="plate"' split.scad

- Cut plane: the inner floor surface (z = -40.35 in Tuny's model coordinates).
- Four 8 mm bosses in the body and four 2 mm pads on the plate, each with a 4.3 x 2.2 mm magnet pocket. The rear pair sits at x = 30 to clear the power-jack hole.
- A locating lip on the plate, 0.4 mm clearance to the walls. Tuny's cavity has a ~2 mm
  fillet where the walls meet the floor, so the lip and pads are chamfered 45 degrees (FIL)
  to clear it. The first two test plates (2026-12-10/11) had no chamfer and would not seat;
  more side clearance did not help.
