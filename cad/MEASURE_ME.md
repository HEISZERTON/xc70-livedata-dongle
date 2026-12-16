# Enclosure v3: what to check before printing the full box

The values are at the top of `obd2_enclosure.scad`. After changing them, re-export in OpenSCAD with F6 then F7.
Print `enclosure_fit_test.stl` first. It has the plug end, the USB-C wall and the header wall.

The lid hooks into a slot along the top of the back wall, then 2 M2.5 countersunk screws hold it at the plug end.

## Box
69 wide x 46 deep x 25 tall (with the lid). The OBD2 plug sticks out 24 mm.

## Still guesses (caliper these)
| Param | Guess | What it is |
|---|---|---|
| obd_out_len | 24.0 | plug length from the groove to the front face |
| obd_groove / obd_groove_d | 2.0 wide / 1.0 deep | groove behind the plug body (the box wall sits in it) |
| obd_rim_w x obd_rim_h x obd_rim_t | 43 x 20 x 2 | back lip |
| obd_chamf_h | 4.0 | height of the angled top corners |
| esp_holes | 2.5 mm in from each corner | ESP32 hole centres |
| hdr_fl_t | 6.0 | header flange thickness |
| hdr_body_h / hdr_body_d | 10 / 7 | header body behind the flange: height, and how far it sticks in |
| hdr_hole_in | 5.0 | header flange hole centre, measured from each end |

## Hardware (all M2.5, all into brass heat-set inserts 3.5 OD x 4 long, 3.6 mm holes)
- 6x M2.5 x 12 pan head: 4 go down through the shelf and its printed legs, through the ESP32, into the floor inserts (about 3.4 mm of thread in the insert)
- 2x M2.5 x 8 countersunk: lid at the plug end (the back edge hooks into the back wall)
- (the other 2 M2.5 x 12 go through the header flange into the inserts behind the wall; no cutting needed)
- 8x M2.5 heat-set inserts: 4 floor bosses, 2 lid posts, 2 header bosses
- Header: cut its 4 pins to about 3 mm, solder the wires on with heat-shrink, and lead the wires straight up
- Print the shelf top-down (legs up). The legs are 5 mm OD, so check they clear any parts next to your ESP32's mounting holes.
