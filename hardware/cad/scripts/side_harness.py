"""Nominal paths from the three switches to the ESP edge, in assembly mm.

The ground branches represent stripped joins. Confirm pin pairs before soldering.
"""
import math
import numpy as np

WIRE_RADIUS = .55


def switch_paths():
    """Bend three signal leads above the shelf and ground over the wall."""
    paths = {}
    # Terminal X, horizontal run height and final X/Z at the ESP edge.
    for name, x, z, end_x, end_z in (
        ("1", -3.85, 8.55, -8.35, 10.55),
        ("2", 5.15, 7.05, -8.35, 9.0),
        ("3", 14.15, 5.55, -6.35, 9.0),
        ("G", 18.65, 12.2, -8.35, 12.2),
    ):
        y = 14.3 if name == "G" else 15.05
        points = [(x, 15.05, 10.25)]
        if name == "G":
            points.extend([(x, 15.05, 11.45), (18.3, 14.85, 12.), (17.65, y, z)])
        else:
            r = min(10.25-z, 2.1)
            for a in np.linspace(0, math.pi/2, 10):
                points.append((x-r+r*math.cos(a), y, z+r-r*math.sin(a)))
        # Turn at the open left end. Fan out above the battery leads.
        for a in np.linspace(0, math.pi/2, 18):
            points.append((-6.15-2.2*math.sin(a), y-2.2+2.2*math.cos(a), z))
        for u in np.linspace(0, 1, 25)[1:]:
            t = (1-math.cos(u*math.pi))*.5
            q = (1-math.cos(min(1, u*1.7)*math.pi))*.5
            points.append((-8.35+(end_x+8.35)*q, (y-2.2)*(1-u)+6.1*u, z+(end_z-z)*t))
        points.append((end_x, -.3, end_z))
        paths[name] = [np.array(points)]
    for x in (.65, 9.65):
        paths["G"].append(np.array([(x,15.05,10.25), (x,15.05,11.45),
                                    (x,14.85,12.), (x,14.3,12.2)]))
    return paths
