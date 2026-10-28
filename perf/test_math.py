"""jora.math against PyGLM, numpy and pyrr on the same operations.

    python perf/test_math.py [--rounds 30] [--budget 0.03]
                                    the timing table (ns per call, best of interleaved rounds)
    python -m pytest perf -q        that every library computes the same thing, so the table compares like with like

Conventions differ, so each backend states its operation in its own terms:
- jora: stored row i is the image of axis i; `a @ b` applies b, then a; `m @ vec3` is a point.
- glm:  column-major, the same 16 floats; `a * b` applies b, then a.
- numpy and pyrr: row vectors, `v @ m`; applying b then a is `b @ a` (pyrr: multiply(b, a)).
Missing libraries are skipped.
"""

from __future__ import annotations

import math
import operator
import os
import sys
import time
from collections.abc import Callable
from typing import Any

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "bin"))

from jora import math as jm  # noqa: E402

try:
    import numpy as np
except ImportError:  # pragma: no cover
    np = None  # type: ignore[assignment]
try:
    from pyglm import glm
except ImportError:  # pragma: no cover
    try:
        import glm  # type: ignore[no-redef]
    except ImportError:
        glm = None
try:
    import pyrr
except ImportError:  # pragma: no cover
    pyrr = None

# One scene for everyone: scale, rotation (x, y, z, w), translation, a projection.
SCALE = (1.5, 0.5, 2.0)
TURN = (0.18257419, 0.36514837, 0.54772256, 0.73029674)  # unit
MOVE = (10.0, -3.0, 2.0)
TURN2 = (-0.5, 0.5, 0.5, 0.5)  # unit
FOV, ASPECT, NEAR, FAR = 60.0, 1.5, 0.1, 100.0

Ops = dict[str, Callable[[], Any]]


def jora_ops() -> Ops:
    a, b = jm.f32vec3(1, 2, 3), jm.f32vec3(4, 5, 6)
    s, q, t = jm.f32vec3(*SCALE), jm.f32quat(*TURN), jm.f32vec3(*MOVE)
    m = jm.f32mat4.scale_rotate_translate(s, q, t)
    p = jm.f32mat4.perspective(FOV, ASPECT, NEAR, FAR)
    v = jm.f32vec4(1, 2, 3, 1)
    acc = jm.f32vec3(1, 2, 3)
    q2 = jm.f32quat(*TURN2)
    return {
        "vec3(1, 2, 3)":   lambda: jm.f32vec3(1, 2, 3),
        "vec3 + vec3":     lambda: a + b,
        "vec3 * 2.0":      lambda: a * 2.0,
        "dot(vec3, vec3)": lambda: jm.f32vec3.dot(a, b),
        "srt(s, q, t)":    lambda: jm.f32mat4.scale_rotate_translate(s, q, t),
        "perspective":     lambda: jm.f32mat4.perspective(FOV, ASPECT, NEAR, FAR),
        "proj . model":    lambda: p @ m,
        "mat4 . vec4":     lambda: m @ v,
        "inverse(mat4)":   lambda: ~m,
        "turn +x":         lambda: q.dir_x,
        "vec3 += vec3":    lambda: operator.iadd(acc, b),
        "cross":           lambda: jm.f32vec3.cross(a, b),
        "normalize":       lambda: a.normalized(),
        "quat * quat":     lambda: q * q2,
        "quat . vec3":     lambda: q @ a,
        "slerp":           lambda: jm.f32quat.lerp(q, q2, 0.3),
        "transpose":       lambda: m.transposed(),
        "det":             lambda: m.det,
        "mat4 -> bytes":   lambda: bytes(m),
    }


def glm_ops() -> Ops:
    a, b = glm.vec3(1, 2, 3), glm.vec3(4, 5, 6)
    s, t = glm.vec3(*SCALE), glm.vec3(*MOVE)
    q = glm.quat(TURN[3], TURN[0], TURN[1], TURN[2])               # w first
    m = glm.translate(t) * glm.mat4_cast(q) * glm.scale(s)
    p = glm.perspectiveLH_ZO(math.radians(FOV), ASPECT, NEAR, FAR)
    v = glm.vec4(1, 2, 3, 1)
    x = glm.vec3(1, 0, 0)
    acc = glm.vec3(1, 2, 3)
    q2 = glm.quat(TURN2[3], TURN2[0], TURN2[1], TURN2[2])
    return {
        "vec3(1, 2, 3)":   lambda: glm.vec3(1, 2, 3),
        "vec3 + vec3":     lambda: a + b,
        "vec3 * 2.0":      lambda: a * 2.0,
        "dot(vec3, vec3)": lambda: glm.dot(a, b),
        "srt(s, q, t)":    lambda: glm.translate(t) * glm.mat4_cast(q) * glm.scale(s),
        "perspective":     lambda: glm.perspectiveLH_ZO(math.radians(FOV), ASPECT, NEAR, FAR),
        "proj . model":    lambda: p * m,
        "mat4 . vec4":     lambda: m * v,
        "inverse(mat4)":   lambda: glm.inverse(m),
        "turn +x":         lambda: q * x,
        "vec3 += vec3":    lambda: operator.iadd(acc, b),
        "cross":           lambda: glm.cross(a, b),
        "normalize":       lambda: glm.normalize(a),
        "quat * quat":     lambda: q * q2,
        "quat . vec3":     lambda: q * a,
        "slerp":           lambda: glm.slerp(q, q2, 0.3),
        "transpose":       lambda: glm.transpose(m),
        "det":             lambda: glm.determinant(m),
        "mat4 -> bytes":   lambda: m.to_bytes(),                    # bytes(m) is the transpose: a (4, 4) F-order view
    }


def _np_srt(s, q, t):
    qx, qy, qz, qw = q
    sx, sy, sz = s
    xx, yy, zz = 2 * qx * qx, 2 * qy * qy, 2 * qz * qz
    xy, xz, yz = 2 * qx * qy, 2 * qx * qz, 2 * qy * qz
    wx, wy, wz = 2 * qw * qx, 2 * qw * qy, 2 * qw * qz
    return np.array([
        [sx * (1 - yy - zz), sx * (xy + wz), sx * (xz - wy), 0.0],
        [sy * (xy - wz), sy * (1 - xx - zz), sy * (yz + wx), 0.0],
        [sz * (xz + wy), sz * (yz - wx), sz * (1 - xx - yy), 0.0],
        [t[0], t[1], t[2], 1.0],
    ], dtype=np.float32)


def _np_perspective(fov, aspect, near, far):
    y = 1.0 / math.tan(math.radians(fov) / 2)
    return np.array([
        [y / aspect, 0, 0, 0],
        [0, y, 0, 0],
        [0, 0, far / (far - near), 1],
        [0, 0, -near * far / (far - near), 0],
    ], dtype=np.float32)


def _np_turn_x(q):
    x, y, z, w = q
    return np.array([1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w)], dtype=np.float32)


def _np_qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return np.array([aw * bx + ax * bw + ay * bz - az * by,
                     aw * by - ax * bz + ay * bw + az * bx,
                     aw * bz + ax * by - ay * bx + az * bw,
                     aw * bw - ax * bx - ay * by - az * bz], dtype=np.float32)


def _np_qturn(q, v):
    u, w = q[:3], q[3]
    t = 2 * np.cross(u, v)
    return v + w * t + np.cross(u, t)


def _np_slerp(a, b, t):
    d = float(a @ b)
    if d < 0:
        b, d = -b, -d
    if d > 0.9995:
        r = a + (b - a) * t
        return r / np.linalg.norm(r)
    angle = math.acos(d)
    return (math.sin((1 - t) * angle) * a + math.sin(t * angle) * b) / math.sin(angle)


def numpy_ops() -> Ops:
    f32 = np.float32
    a, b = np.array([1, 2, 3], f32), np.array([4, 5, 6], f32)
    m = _np_srt(SCALE, TURN, MOVE)
    p = _np_perspective(FOV, ASPECT, NEAR, FAR)
    v = np.array([1, 2, 3, 1], f32)
    acc = np.array([1, 2, 3], f32)
    q, q2 = np.array(TURN, f32), np.array(TURN2, f32)
    return {
        "vec3(1, 2, 3)":   lambda: np.array([1, 2, 3], f32),
        "vec3 + vec3":     lambda: a + b,
        "vec3 * 2.0":      lambda: a * 2.0,
        "dot(vec3, vec3)": lambda: float(a @ b),
        "srt(s, q, t)":    lambda: _np_srt(SCALE, TURN, MOVE),
        "perspective":     lambda: _np_perspective(FOV, ASPECT, NEAR, FAR),
        "proj . model":    lambda: m @ p,
        "mat4 . vec4":     lambda: v @ m,
        "inverse(mat4)":   lambda: np.linalg.inv(m),
        "turn +x":         lambda: _np_turn_x(TURN),
        "vec3 += vec3":    lambda: operator.iadd(acc, b),
        "cross":           lambda: np.cross(a, b),
        "normalize":       lambda: a / np.linalg.norm(a),
        "quat * quat":     lambda: _np_qmul(q, q2),
        "quat . vec3":     lambda: _np_qturn(q, a),
        "slerp":           lambda: _np_slerp(q, q2, 0.3),
        "transpose":       lambda: m.T,                             # a view: numpy's idiom, no copy
        "det":             lambda: float(np.linalg.det(m)),
        "mat4 -> bytes":   lambda: m.tobytes(),
    }


def pyrr_ops() -> Ops:
    f32 = np.float32
    a, b = pyrr.vector3.create(1, 2, 3, dtype=f32), pyrr.vector3.create(4, 5, 6, dtype=f32)
    s, t = np.array(SCALE, f32), np.array(MOVE, f32)
    q = np.array(TURN, f32)                                        # x, y, z, w as jora

    def srt():
        # pyrr's quaternion matrix is the transpose of a row-vector rotation: undo it.
        return pyrr.matrix44.multiply(pyrr.matrix44.multiply(pyrr.matrix44.create_from_scale(s, dtype=f32),
                                                             pyrr.matrix44.create_from_quaternion(q, dtype=f32).T),
                                      pyrr.matrix44.create_from_translation(t, dtype=f32))

    m = srt()
    p = _np_perspective(FOV, ASPECT, NEAR, FAR)                    # pyrr has only the GL right-handed one
    v = np.array([1, 2, 3, 1], f32)
    x = np.array([1, 0, 0], f32)
    acc = pyrr.vector3.create(1, 2, 3, dtype=f32)
    q2 = np.array(TURN2, f32)
    return {
        "vec3(1, 2, 3)":   lambda: pyrr.vector3.create(1, 2, 3, dtype=f32),
        "vec3 + vec3":     lambda: a + b,
        "vec3 * 2.0":      lambda: a * 2.0,
        "dot(vec3, vec3)": lambda: float(pyrr.vector.dot(a, b)),
        "srt(s, q, t)":    srt,
        "perspective":     lambda: pyrr.matrix44.create_perspective_projection(FOV, ASPECT, NEAR, FAR, dtype=f32),
        "proj . model":    lambda: pyrr.matrix44.multiply(m, p),
        "mat4 . vec4":     lambda: pyrr.matrix44.apply_to_vector(m, v),
        "inverse(mat4)":   lambda: pyrr.matrix44.inverse(m),
        "turn +x":         lambda: pyrr.quaternion.apply_to_vector(q, x),
        "vec3 += vec3":    lambda: operator.iadd(acc, b),
        "cross":           lambda: pyrr.vector3.cross(a, b),
        "normalize":       lambda: pyrr.vector.normalize(a),
        "quat * quat":     lambda: pyrr.quaternion.cross(q, q2),
        "quat . vec3":     lambda: pyrr.quaternion.apply_to_vector(q, a),
        "slerp":           lambda: pyrr.quaternion.slerp(q, q2, 0.3),
        "transpose":       lambda: m.T,                             # pyrr has none: numpy's view
        "det":             lambda: float(np.linalg.det(m)),         # pyrr has none
        "mat4 -> bytes":   lambda: m.tobytes(),
    }


BACKENDS: dict[str, Callable[[], Ops]] = {"jora": jora_ops}
if glm is not None:
    BACKENDS["glm"] = glm_ops
if np is not None:
    BACKENDS["numpy"] = numpy_ops
    if pyrr is not None:
        BACKENDS["pyrr"] = pyrr_ops

# Same operation, different meaning: left out of the agreement check, still timed.
DIFFERENT = {("pyrr", "perspective")}                               # GL right-handed, z in [-1, 1]


def flat(value: Any) -> list[float]:
    """Any backend's result as floats in jora's memory order: a number, an array, or a buffer of floats."""
    if isinstance(value, (int, float)):
        return [float(value)]
    if np is not None and isinstance(value, np.ndarray):
        return [float(x) for x in value.reshape(-1)]
    if glm is not None and isinstance(value, glm.quat):
        return [value.x, value.y, value.z, value.w]                            # glm lays w first
    if glm is not None and isinstance(value, glm.mat4):
        return [float(x) for column in value.to_list() for x in column]       # columns: jora's rows
    return list(memoryview(value).cast("B").cast("f"))


# agreement -------------------------------------------------------------------------------------

def test_every_backend_computes_what_jora_computes():
    want = {name: flat(op()) for name, op in jora_ops().items()}
    for backend, make in BACKENDS.items():
        for name, op in make().items():
            if (backend, name) in DIFFERENT:
                continue
            got = flat(op())
            assert len(got) == len(want[name]), (backend, name)
            for g, w in zip(got, want[name]):
                assert abs(g - w) <= 1e-4 * max(1.0, abs(w)), (backend, name, got, want[name])


def test_the_table_has_every_operation_for_every_backend():
    names = list(jora_ops())
    for make in BACKENDS.values():
        assert list(make()) == names


# timing ----------------------------------------------------------------------------------------

UNROLL = 10                                                       # calls per loop iteration


def calibrate(op: Callable[[], Any], budget: float) -> int:
    """Loop iterations (UNROLL calls each) of `op` that take about `budget` seconds."""
    count = 1
    while True:
        spent = run(op, count) * count * UNROLL
        if spent >= budget * 1e9 / 4:
            return max(1, int(count * budget * 1e9 / spent))
        count *= 2


def run(op: Callable[[], Any], count: int) -> float:
    """ns per call over `count` iterations of UNROLL calls: the loop's own cost is spread thin."""
    start = time.perf_counter_ns()
    for _ in range(count):
        op(); op(); op(); op(); op(); op(); op(); op(); op(); op()  # noqa: E702
    return (time.perf_counter_ns() - start) / (count * UNROLL)


def measure_all(rounds: int = 30, budget: float = 0.03) -> dict[str, dict[str, tuple[float, float]]]:
    """(best, median) ns per call of every operation of every backend. Rounds go over all of them in
    turn, so a clock that speeds up or a noisy moment hits every backend alike; the first round only
    warms up."""
    ops = {backend: make() for backend, make in BACKENDS.items()}
    counts = {(b, n): calibrate(op, budget) for b, table in ops.items() for n, op in table.items()}
    samples: dict[tuple[str, str], list[float]] = {key: [] for key in counts}
    for round in range(rounds + 1):
        for (b, n), count in counts.items():
            ns = run(ops[b][n], count)
            if round:
                samples[b, n].append(ns)
    result: dict[str, dict[str, tuple[float, float]]] = {b: {} for b in ops}
    for (b, n), values in samples.items():
        values.sort()
        result[b][n] = (values[0], values[len(values) // 2])
    return result


def raise_priority() -> None:
    """High priority for this process while it measures (Windows): background work interrupts less."""
    if sys.platform == "win32":
        import ctypes
        HIGH_PRIORITY_CLASS = 0x80
        ctypes.windll.kernel32.SetPriorityClass(ctypes.windll.kernel32.GetCurrentProcess(), HIGH_PRIORITY_CLASS)


NOISY = 0.10                                                       # median over best above this: marked ~


def table(rounds: int = 30, budget: float = 0.03) -> str:
    names = list(jora_ops())
    timings = measure_all(rounds, budget)
    width = max(len(n) for n in names)
    head = f"{'ns per call':<{width}}" + "".join(f"{b:>20}" for b in timings)
    lines = [head, "-" * len(head)]
    for name in names:
        base = timings["jora"][name][0]
        cells = []
        for backend in timings:
            best, median = timings[backend][name]
            mark = "*" if (backend, name) in DIFFERENT else ("~" if median > best * (1 + NOISY) else " ")
            cells.append(f"{best:9.0f}{mark}" + ("" if backend == "jora" else f" x{best / base:5.1f}").ljust(8))
        lines.append(f"{name:<{width}}" + "".join(f"{c:>20}" for c in cells))
    versions = [f"python {sys.version.split()[0]}"]
    if glm is not None:
        versions.append(f"PyGLM {getattr(glm, '__version__', '?')}")
    if np is not None:
        versions.append(f"numpy {np.__version__}")
    if pyrr is not None:
        versions.append(f"pyrr {pyrr.__version__}")
    lines += ["",
              f"best of {rounds} interleaved rounds of ~{budget * 1e3:.0f} ms per cell, {UNROLL} calls per loop iteration",
              "x: time relative to jora (higher is slower); *: not the same operation; "
              f"~: noisy (median > best + {NOISY:.0%})",
              "each call includes the Python call of a lambda, the same for every backend",
              ", ".join(versions)]
    return "\n".join(lines)


if __name__ == "__main__":
    import argparse

    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--rounds", type=int, default=30, help="measured rounds over every cell (default 30)")
    parser.add_argument("--budget", type=float, default=0.03, help="seconds per cell per round (default 0.03)")
    arguments = parser.parse_args()
    raise_priority()
    print(table(arguments.rounds, arguments.budget))
