"""A universe budding smaller copies of itself along logarithmic spirals."""
import math
import random

from story_event_horizon_mesh import Mesh, add, basis, mul


def firmament_mesh():
    mesh = Mesh('BetweenStars', 'Celestial sphere beyond the flight.')
    mesh.sphere((0, 0, 0), 86000, 'white', 48, 24)
    return mesh


def archipelago_mesh():
    """One draw for the distant families, with smaller worlds in each one's wake."""
    mesh = Mesh('DistantUniverses', 'A tilted belt of recursively branching worlds.')
    rng = random.Random(91337)

    def family(center, size, depth):
        sides = (8, 12, 20)[depth]
        mesh.sphere(center, size, 'white', sides, sides // 2)
        if depth:
            phase = rng.uniform(0, math.tau)
            u, v = basis(center)
            for i in range(3):
                a = phase + i * 2.4
                direction = add(mul(u, math.cos(a)), mul(v, math.sin(a)))
                offset = mul(direction, size * (1.6 + i * 0.9))
                family(add(center, offset), size * (0.38 - 0.09 * i), depth - 1)

    for i in range(54):
        angle = i * math.tau / 54
        reach = rng.uniform(33500, 63000)
        latitude = 0.54 * math.sin(angle + 0.7) + rng.uniform(-0.4, 0.4)
        equator = reach * math.cos(latitude)
        center = (equator * math.sin(angle), reach * math.sin(latitude), equator * math.cos(angle))
        family(center, reach * rng.uniform(0.005, 0.036), 2)
    return mesh


def boundary_mesh():
    """The pole at the origin meets the band. Keep a clear path along +Y."""
    mesh = Mesh('ContactSurface', 'Nested universes down to the contact pole.')
    radius = 9400
    mesh.sphere((0, -radius, 0), radius, 'white', 160, 96)

    def bud(center, axis, size, phase, depth):
        sides = (8, 16, 36)[depth]
        mesh.sphere(center, size, 'white', sides, sides // 2)
        if not depth:
            return
        u, v = basis(axis)
        for i in range(5):
            angle = phase + math.tau * i / 5
            tangent = add(mul(u, math.cos(angle)), mul(v, math.sin(angle)))
            direction = add(mul(axis, 0.6), mul(tangent, 0.8))
            child = size * (0.33 - 0.042 * i)
            bud(add(center, mul(direction, size + child)), direction, child, angle, depth - 1)

    for arm in range(3):
        for step in range(16):
            angle = arm * math.tau / 3 + step * 0.47
            polar = 1.46 * 0.64 ** step
            axis = (math.sin(polar) * math.cos(angle), math.cos(polar),
                    math.sin(polar) * math.sin(angle))
            size = radius * math.sin(polar) * (0.23 - arm * 0.035)
            center = add((0, -radius, 0), mul(axis, radius + size))
            bud(center, axis, size, angle, 2)
    return mesh
