#!/usr/bin/env python3
"""Create a random cloud of equal droplets in the laser beam, seen by one or more cameras.

    make_beam_snapshot.py build/beam                    1,000 droplets, cameras at 90 and 45 deg
    make_beam_snapshot.py build/beam -n 5000 --angles 30 90 --seed 7

Writes particles.dat and, for every camera, cam_<angle>.cfg and an empty folder cam_<angle> for the
images. All cameras see the same droplets. The droplets are spread evenly in a cylinder along the
laser (+x). This is a simple test cloud, not a realistic spray. The commands to run detscat are
printed at the end. The same settings and seed always give the same cloud.
"""
import argparse
import pathlib

import numpy as np

ROOT = pathlib.Path(__file__).resolve().parent.parent
WAVELENGTH_NM = 532.0


def beam_positions(n, radius, length, rng):
    """n random positions (m) in a cylinder along +x, centered at the origin. Shape (n,3)."""

    x = rng.uniform(-length/2, length/2, n)
    phi = rng.uniform(0, 2*np.pi, n)
    r = radius * np.sqrt(rng.uniform(0, 1, n))
    y = r * np.cos(phi)
    z = r * np.sin(phi)
    return np.column_stack((x, y, z))


def write_particles(path, positions, radius_um, wavelength_nm, table_dir):
    """Write equal spheres at positions (m) as a detscat particle file."""

    n = len(positions)

    with open(path, "w") as f:
        f.write("$(StartTypes)\n")
        f.write("# Number of particle types\n")
        f.write("1\n")
        f.write(f"sphere {table_dir}\n")
        f.write("$(EndTypes)\n")
        f.write("$(StartParticles)\n")
        f.write("# Number of particles\n")
        f.write(f"{n}\n")
        f.write("# Type  wavelength [nm]  eff. radius [um]  (a1_x a1_y a1_z)  (a2_x a2_y a2_z)  (x y z)[um]\n")
        # Positions in um with 6 decimals (1 pm): rounding changes the phase by about 1e-5 rad
        for x, y, z in positions * 1e6:
            f.write(f"sphere  {wavelength_nm:g}  {radius_um:g}  1.0  0.0  0.0  0.0  1.0  0.0  "
                    f"{x:14.6f}  {y:14.6f}  {z:14.6f}\n")
        f.write("$(EndParticles)\n")


def write_config(path, particles_path, camera_angle_deg, distance, wavelength_nm):
    """Write a config with the laser along +x and a camera at the given angle to the beam.

    The camera looks at the origin from distance (m), in the x-z plane. The angle is the scattering
    angle theta: 0 looks into the laser, 90 is from the side (+z), 180 looks along the laser. The
    plane in focus goes through the origin. particles_path must be valid from the folder in which
    detscat runs.
    """
    angle = np.radians(camera_angle_deg)
    to_camera = np.array([np.cos(angle), 0.0, np.sin(angle)])

    def vector(v):
        return "[" + ", ".join(f"{x:.12f}" for x in v) + "]"

    with open(path, "w") as f:
        f.write(f"""\
# Written by make_beam_snapshot.py: camera at {camera_angle_deg:g} deg to the beam

# Laser
wavelength_nm                   = {wavelength_nm}
pulse_energy_mj                 = 25
pulse_width_ns                  = 29.0e-03
beam_diameter_mm                = 10.0
e01_coefficient                 = [1.0, 0.0]
e02_coefficient                 = [0.0, 0.0]
light_source_direction          = [1.0, 0.0, 0.0]

# Particles
particles_definition_file       = {particles_path}

# Camera. The sensor is small (pixels of 3.1 um), so that a cloud of 2 mm fills it.
camera_center_position_m        = {vector(distance * to_camera)}
camera_direction                = {vector(-to_camera)}
focal_length_mm                 = 300.0
focus_distance_m                = {distance:.12g}
f_number                        = 8
sensor_width_mm                 = 4.0
sensor_height_mm                = 2.5
sensor_resolution_x_px          = 1280
sensor_resolution_y_px          = 800
""")


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0],
                                 formatter_class=argparse.ArgumentDefaultsHelpFormatter)
    ap.add_argument("out", type=pathlib.Path, help="output folder, created if needed")
    ap.add_argument("-n", type=int, default=1000, help="number of droplets")
    ap.add_argument("--diameter", type=float, default=2.0, help="diameter of the cloud in mm")
    ap.add_argument("--length", type=float, default=2.0, help="length of the cloud in mm")
    ap.add_argument("--droplet-radius", type=float, default=0.5,
                    help="in um; detscat uses the closest DDSCAT table, so it must match --table")
    ap.add_argument("--table", type=pathlib.Path, default=ROOT / "data/sphere_a0.50_532nm",
                    help="folder with the DDSCAT table")
    ap.add_argument("--angles", type=float, nargs="+", default=[90.0, 45.0],
                    help="camera angles to the beam in deg")
    ap.add_argument("--distance", type=float, default=0.6,
                    help="camera to the middle of the cloud in m, more than 0.3")
    ap.add_argument("--seed", type=int, default=1, help="seed of the random numbers")
    args = ap.parse_args()

    if min(args.n, args.diameter, args.length, args.droplet_radius) <= 0:
        ap.error("number of droplets and sizes must be larger than 0")
    if not (args.table / "ddscat.par").is_file():
        ap.error(f"no ddscat.par in {args.table}")

    # Absolute paths in the files, so that detscat can run from any folder
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    particles = out / "particles.dat"
    positions = beam_positions(args.n, args.diameter / 2 * 1e-3, args.length * 1e-3,
                               np.random.default_rng(args.seed))
    write_particles(particles, positions, args.droplet_radius, WAVELENGTH_NM,
                    f"{args.table.resolve()}/")

    volume_cm3 = np.pi * (args.diameter / 20) ** 2 * args.length / 10
    print(f"{args.n} droplets, {args.n / volume_cm3:.3g} per cm^3. Run:")
    for angle in args.angles:
        name = f"cam_{angle:g}"
        write_config(out / f"{name}.cfg", particles, angle, args.distance, WAVELENGTH_NM)
        (out / name).mkdir(exist_ok=True)
        print(f"  build/detscat -o {out / name} {out / name}.cfg")


if __name__ == "__main__":
    main()
