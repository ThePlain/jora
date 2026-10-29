"""jora.math against plain-Python references. Values are float32: comparisons go through `f32` or a
tolerance."""

from __future__ import annotations

import math
import os
import random
import struct
import sys

import pytest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "bin"))

from jora import math as m  # noqa: E402
from jora.math import f32mat4, f32quat, f32rect, f32vec2, f32vec3, f32vec4  # noqa: E402

TYPES = [(f32vec2, 2), (f32vec3, 3), (f32vec4, 4), (f32quat, 4), (f32rect, 4), (f32mat4, 16)]
ARITHMETIC = [(f32vec2, 2), (f32vec3, 3), (f32vec4, 4)]


def f32(x: float) -> float:
    return struct.unpack("f", struct.pack("f", x))[0]


def close(u, v, eps: float = 1e-5) -> bool:
    u, v = list(u), list(v)
    return len(u) == len(v) and all(abs(a - b) <= eps * max(1.0, abs(b)) for a, b in zip(u, v))


# references ------------------------------------------------------------------------------------

def unit_quat(rng: random.Random) -> tuple[float, float, float, float]:
    q = [rng.gauss(0, 1) for _ in range(4)]
    n = math.sqrt(sum(c * c for c in q))
    return tuple(f32(c / n) for c in q)  # type: ignore[return-value]


def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by,
            aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw,
            aw * bw - ax * bx - ay * by - az * bz)


def rotate(q, v):
    x, y, z, w = q
    return qmul(qmul(q, (*v, 0.0)), (-x, -y, -z, w))[:3]


def rows(mat: f32mat4) -> list[list[float]]:
    t = list(mat)
    return [t[i * 4:i * 4 + 4] for i in range(4)]


def apply(mat: f32mat4, v4) -> list[float]:
    r = rows(mat)
    return [sum(v4[i] * r[i][c] for i in range(4)) for c in range(4)]


def random_matrix(rng: random.Random) -> f32mat4:
    return f32mat4(*(rng.uniform(-3, 3) for _ in range(16)))


# layout ----------------------------------------------------------------------------------------

@pytest.mark.parametrize("cls,n", TYPES)
def test_every_type_is_n_packed_float32_through_the_buffer_protocol(cls, n):
    value = cls(*range(1, n + 1))
    view = memoryview(value)
    assert (view.format, view.itemsize, view.shape, view.nbytes, view.readonly) == ("f", 4, (n,), 4 * n, False)
    assert view.c_contiguous and list(view) == list(value) == [float(i) for i in range(1, n + 1)]
    assert len(value) == n and value[n - 1] == n and bytes(view) == struct.pack(f"{n}f", *range(1, n + 1))
    with pytest.raises(IndexError):
        value[n]
    view[0] = 42.0                                                     # the view is the value
    assert value[0] == 42.0
    raw = memoryview(value).cast("B")                                  # and plain bytes work too
    assert raw.nbytes == 4 * n


@pytest.mark.parametrize("cls,n", TYPES)
def test_values_are_float32_mutable_comparable_and_unhashable(cls, n):
    a = cls(*[0.1] * n)
    assert all(c == f32(0.1) for c in a)
    b = a.copy()
    assert a == b and a is not b and not (a != b)
    memoryview(b)[0] = 5.0
    assert a != b and a[0] == f32(0.1)                                 # a copy owns its floats
    with pytest.raises(TypeError):
        hash(a)
    assert (a == tuple(a)) is False                                    # only the same type compares


def test_numpy_reads_the_values_without_a_copy_or_an_array_hook():
    numpy = pytest.importorskip("numpy")
    for cls, n in TYPES:
        value = cls(*range(n))
        arr = numpy.asarray(value)
        assert arr.dtype == numpy.float32 and arr.shape == (n,) and list(arr) == list(value)
        arr[0] = 7
        assert value[0] == 7
        assert numpy.asarray(value, dtype=numpy.float64).dtype == numpy.float64


def test_defaults_and_fields():
    assert tuple(f32vec2()) == (0, 0) and tuple(f32vec3()) == (0, 0, 0) and tuple(f32vec4()) == (0, 0, 0, 0)
    assert tuple(f32quat()) == (0, 0, 0, 1) and tuple(f32rect()) == (0, 0, 0, 0)
    assert tuple(f32mat4()) == tuple(float(i == j) for i in range(4) for j in range(4))
    v = f32vec4(y=2, w=4)
    v.x, v.z = 1, 3
    assert tuple(v) == (1, 2, 3, 4)
    mat = f32mat4(m43=5)
    mat.m12 = 7
    assert mat.m43 == 5 and mat[1] == 7 and mat.m11 == 1
    with pytest.raises(TypeError):
        f32vec2("x")


def test_reprs():
    assert repr(f32vec2(1, 2)) == "f32vec2(1.000, 2.000)"
    assert repr(f32vec3(1, 2, 3)) == "f32vec3(1.000, 2.000, 3.000)"
    assert repr(f32vec4(1, 2, 3, 4)) == "f32vec4(1.000, 2.000, 3.000, 4.000)"
    assert repr(f32quat()) == "f32quat(0.000, 0.000, 0.000, 1.000)"
    assert repr(f32rect(1, 2, 3, 4)) == "f32rect(1.000, 2.000, 3.000, 4.000)"     # the engine's had none
    assert repr(f32mat4()).startswith("f32mat4(\n    1.0000, 0.0000, 0.0000, 0.0000,\n")
    assert repr(f32mat4()).endswith("0.0000, 0.0000, 0.0000, 1.0000,\n)")


# arithmetic ------------------------------------------------------------------------------------

@pytest.mark.parametrize("cls,n", ARITHMETIC)
def test_arithmetic_is_component_wise_with_vectors_and_numbers_on_either_side(cls, n):
    a, b = cls(*range(1, n + 1)), cls(*range(2, n + 2))
    pa, pb = list(range(1, n + 1)), list(range(2, n + 2))
    assert tuple(a + b) == tuple(x + y for x, y in zip(pa, pb))
    assert tuple(a - b) == tuple(x - y for x, y in zip(pa, pb))
    assert tuple(a * b) == tuple(x * y for x, y in zip(pa, pb))
    assert close(a / b, [x / y for x, y in zip(pa, pb)])
    assert tuple(a + 1) == tuple(1 + a) == tuple(x + 1 for x in pa)
    assert tuple(a - 1) == tuple(x - 1 for x in pa) and tuple(1 - a) == tuple(1 - x for x in pa)
    assert tuple(a * 2) == tuple(2 * a) == tuple(x * 2 for x in pa)
    assert close(a / 2, [x / 2 for x in pa]) and close(2 / a, [2 / x for x in pa])
    assert tuple(a * True) == tuple(a)
    alias = a
    a += 1                                                             # in place: the same object
    assert a is alias and tuple(alias) == tuple(x + 1 for x in pa)
    a -= b
    a *= 2
    a /= b
    assert a is alias and close(a, [(x + 1 - y) * 2 / y for x, y in zip(pa, pb)])


@pytest.mark.parametrize("cls,n", ARITHMETIC)
def test_foreign_operands_raise_the_standard_type_error(cls, n):
    a = cls()
    for op, sym in ((lambda x, y: x + y, "+"), (lambda x, y: x - y, "-"),
                    (lambda x, y: x * y, "*"), (lambda x, y: x / y, "/")):
        with pytest.raises(TypeError, match=f"for {re_escape(sym)}"):
            op(a, object())
        with pytest.raises(TypeError):
            op(a, "x")
        with pytest.raises(TypeError):
            op("x", a)
        with pytest.raises(TypeError):
            op(a, [1.0] * n)                                           # a list is no vector
    other = f32vec3() if cls is not f32vec3 else f32vec2()
    with pytest.raises(TypeError):
        a + other                                                      # nor another size


def re_escape(s: str) -> str:
    import re
    return re.escape(s)


def test_the_engine_vec2_raised_an_empty_type_error_now_it_says_what():
    with pytest.raises(TypeError, match=r"unsupported operand type\(s\) for \+: 'jora.math.f32vec2' and 'str'"):
        f32vec2() + "x"


def test_vec4_has_the_whole_arithmetic_the_engine_gave_it_only_mul():
    p, q = f32vec4(1, 2, 3, 4), f32vec4(2, 2, 2, 2)
    assert tuple(p + q) == (3, 4, 5, 6) and tuple(p - q) == (-1, 0, 1, 2) and tuple(p / q) == (0.5, 1, 1.5, 2)


def test_division_by_zero_raises():
    with pytest.raises(ZeroDivisionError):
        f32vec2(1, 1) / 0
    with pytest.raises(ZeroDivisionError):
        f32vec3(1, 1, 1) / f32vec3(1, 0, 1)
    with pytest.raises(ZeroDivisionError):
        1 / f32vec2(1, 0)


def test_dot_lerp_and_angle():
    u, v = f32vec3(1, 2, 3), f32vec3(4, 5, 6)
    assert f32vec3.dot(u, v) == 32 and u.dot(u, v) == 32               # static, as in the engine
    assert tuple(f32vec3.lerp(u, v, 0.5)) == (2.5, 3.5, 4.5) and tuple(f32vec3.lerp(u, v, 0)) == tuple(u)
    assert f32vec4.dot(f32vec4(1, 2, 3, 4), f32vec4(2, 2, 2, 2)) == 20
    a, b = f32vec2(1, 2), f32vec2(3, 6)
    assert tuple(f32vec2.lerp(a, b, 0.5)) == (2, 4) and tuple(f32vec2.lerp(a, b, 1)) == tuple(b)   # static on every vector
    assert tuple(f32vec4.lerp(f32vec4(0, 0, 0, 0), f32vec4(2, 4, 6, 8), 0.25)) == (0.5, 1, 1.5, 2)
    assert f32vec2(1, 0).angle == pytest.approx(math.pi / 2) and f32vec2(0, 1).angle == 0.0
    assert f32vec2(0, -1).angle == pytest.approx(math.pi) and f32vec2(-1, 0).angle == pytest.approx(-math.pi / 2)
    with pytest.raises(TypeError):
        f32vec3.dot(u, f32vec4())
    with pytest.raises(TypeError):
        f32vec2.lerp(a, u, 0.5)


@pytest.mark.parametrize("cls,n", ARITHMETIC)
def test_min_max_and_clamp_are_component_wise(cls, n):
    a, b = cls(*[(-1) ** i * (i + 1) for i in range(n)]), cls(*[0] * n)
    assert list(cls.min(a, b)) == [min(x, 0) for x in a] and list(cls.max(a, b)) == [max(x, 0) for x in a]
    lo, hi = cls(*[-1.5] * n), cls(*[1.5] * n)
    assert list(cls.clamp(a, lo, hi)) == [max(-1.5, min(1.5, x)) for x in a]
    with pytest.raises(TypeError):
        cls.min(a, (0,) * n)                                            # vectors only


# quaternions and rects -------------------------------------------------------------------------

def test_a_quaternions_axes_are_the_rotated_unit_axes():
    rng = random.Random(1)
    for _ in range(200):
        q = unit_quat(rng)
        quat = f32quat(*q)
        assert close(quat.dir_x, rotate(q, (1, 0, 0)), 1e-5)
        assert close(quat.dir_y, rotate(q, (0, 1, 0)), 1e-5)
        assert close(quat.dir_z, rotate(q, (0, 0, 1)), 1e-5)
    s = math.sin(math.pi / 4)
    z90 = f32quat(0, 0, s, math.cos(math.pi / 4))
    assert close(z90.dir_x, (0, 1, 0)) and close(z90.dir_y, (-1, 0, 0)) and close(z90.dir_z, (0, 0, 1))
    assert isinstance(z90.dir_x, f32vec3)


def test_a_rect_has_its_corner_and_size_as_vectors():
    r = f32rect(1, 2, 3, 4)
    assert isinstance(r.xy, f32vec2) and tuple(r.xy) == (1, 2) and tuple(r.wh) == (3, 4)
    r.xy = f32vec2(5, 6)
    r.wh = (7, 8)
    assert tuple(r) == (5, 6, 7, 8)
    corner = r.xy
    corner.x = 100                                                     # a copy, not a view
    assert r.x == 5
    for bad in ((1, 2, 3), "ab", 3, f32vec3()):
        with pytest.raises(TypeError):
            r.xy = bad
    with pytest.raises(TypeError):
        del r.wh
    assert tuple(r) == (5, 6, 7, 8)


# matrices --------------------------------------------------------------------------------------

def test_scale_rotate_translate_scales_then_turns_then_moves():
    rng = random.Random(2)
    for _ in range(200):
        q = unit_quat(rng)
        s = [rng.uniform(0.2, 3) for _ in range(3)]
        t = [rng.uniform(-50, 50) for _ in range(3)]
        p = [rng.uniform(-10, 10) for _ in range(3)]
        mat = f32mat4.scale_rotate_translate(f32vec3(*s), f32quat(*q), f32vec3(*t))
        want = [a + b for a, b in zip(rotate(q, [x * k for x, k in zip(p, s)]), t)]
        assert close(mat @ f32vec3(*p), want, 1e-4)
        assert close(mat @ f32vec4(*p, 0), [*rotate(q, [x * k for x, k in zip(p, s)]), 0], 1e-4)   # a direction is not moved


def test_mat_vec_follows_the_stored_rows_as_axis_images():
    rng = random.Random(3)
    for _ in range(50):
        mat = random_matrix(rng)
        v = [rng.uniform(-5, 5) for _ in range(4)]
        assert close(mat @ f32vec4(*v), apply(mat, v), 1e-4)
        assert close(mat @ f32vec3(*v[:3]), apply(mat, [*v[:3], 1])[:3], 1e-4)   # a point: w = 1, no divide
    mat = random_matrix(rng)
    assert tuple(mat.c1) == tuple(mat)[0:4] and tuple(mat.c4) == tuple(mat)[12:16]
    assert tuple(mat.r1) == tuple(mat)[0::4] and tuple(mat.r4) == tuple(mat)[3::4]


def test_composition_applies_the_right_operand_first():
    rng = random.Random(4)
    for _ in range(50):
        a, b, c = random_matrix(rng), random_matrix(rng), random_matrix(rng)
        v = f32vec4(*(rng.uniform(-2, 2) for _ in range(4)))
        assert close((a @ b) @ v, a @ (b @ v), 1e-3)
        assert close((a @ b) @ c, a @ (b @ c), 1e-3)
    ident = f32mat4()
    mat = random_matrix(rng)
    assert tuple(ident @ mat) == tuple(mat) == tuple(mat @ ident)


def test_the_inverse_undoes_any_invertible_matrix():
    rng = random.Random(5)
    for _ in range(200):
        q = unit_quat(rng)
        s = f32vec3(*(rng.uniform(0.2, 3) for _ in range(3)))         # non-uniform scale too
        t = f32vec3(*(rng.uniform(-50, 50) for _ in range(3)))
        mat = f32mat4.scale_rotate_translate(s, f32quat(*q), t)
        p = f32vec3(*(rng.uniform(-10, 10) for _ in range(3)))
        assert close(~mat @ (mat @ p), p, 1e-3)
        assert close(mat @ ~mat, f32mat4(), 1e-4)
    for _ in range(50):
        mat = random_matrix(rng)
        assert close(mat @ ~mat, f32mat4(), 1e-3) and close(~mat @ mat, f32mat4(), 1e-3)
    p = f32mat4.perspective(60, 1.5, 0.1, 100)
    assert close(p @ ~p, f32mat4(), 1e-4)                               # projections too


def test_the_orthogonal_inverse_undoes_rotation_scale_and_translation():
    rng = random.Random(6)
    for _ in range(200):
        q = unit_quat(rng)
        s = f32vec3(*(rng.choice((-1, 1)) * rng.uniform(0.1, 5) for _ in range(3)))   # non-uniform, mirrored too
        t = f32vec3(*(rng.uniform(-50, 50) for _ in range(3)))
        mat = f32mat4.scale_rotate_translate(s, f32quat(*q), t)
        inv = mat.orthogonal_inverse()
        assert close(inv, ~mat, 1e-4)
        p = f32vec3(*(rng.uniform(-10, 10) for _ in range(3)))
        assert close(inv @ (mat @ p), p, 1e-3)
    turn = f32mat4.scale_rotate_translate(f32vec3(1, 1, 1), f32quat(*unit_quat(rng)), f32vec3())
    r = rows(turn)
    transpose = [r[j][i] if i < 3 and j < 3 else float(i == j == 3) for i in range(4) for j in range(4)]
    assert close(turn.orthogonal_inverse(), transpose, 1e-6)          # a pure turn: its transpose


def test_the_orthogonal_inverse_trusts_its_caller():
    sheared = f32mat4(m21=1)                                           # y's image leans on x: not orthogonal
    assert not close(sheared.orthogonal_inverse(), ~sheared)           # wrong, as documented; ~ is right
    assert close(sheared @ ~sheared, f32mat4())
    with pytest.raises(ValueError, match="singular"):
        f32mat4.scale_rotate_translate(f32vec3(1, 0, 1), f32quat(), f32vec3()).orthogonal_inverse()


def test_the_engines_inverse_bug_is_gone():
    """f32mat4.__invert__ in core.affine dotted the translation with the rotation's rows, not its
    columns: wrong for any turned matrix. This was its strict xfail."""
    s = math.sin(math.pi / 4)
    srt = f32mat4.scale_rotate_translate(f32vec3(1, 1, 1), f32quat(0, 0, s, math.cos(math.pi / 4)), f32vec3(10, 0, 0))
    assert close(~srt @ (srt @ f32vec3(3, 4, 5)), (3, 4, 5), 1e-4)


def test_a_singular_matrix_has_no_inverse():
    with pytest.raises(ValueError, match="singular"):
        ~f32mat4(m11=0)
    with pytest.raises(ValueError):
        ~f32mat4.scale_rotate_translate(f32vec3(1, 0, 1), f32quat(), f32vec3())


def test_matmul_takes_only_math_types():
    mat = f32mat4()
    with pytest.raises(TypeError, match="for @"):
        mat @ 2
    with pytest.raises(TypeError):
        f32vec3() @ mat
    with pytest.raises(TypeError):
        mat @ f32vec2()


# projections -----------------------------------------------------------------------------------

def test_orthographic_maps_the_box_to_clip_space_with_y_down():
    o = f32mat4.orthographic(0, 0, 800, 600, -1, 1)
    assert close(o @ f32vec3(0, 0, 0), (-1, 1, 0)) and close(o @ f32vec3(800, 600, 0), (1, -1, 0))
    assert close(o @ f32vec3(400, 300, 0), (0, 0, 0))
    o = f32mat4.orthographic(10, 20, 100, 50, 2, 10)
    assert close(o @ f32vec3(10, 20, 2), (-1, 1, -1)) and close(o @ f32vec3(110, 70, 10), (1, -1, 1))


def test_perspective_maps_near_far_and_the_frustum_edges():
    p = f32mat4.perspective(90, 2.0, 1.0, 100.0)
    near, far = p @ f32vec4(0, 0, 1, 1), p @ f32vec4(0, 0, 100, 1)
    assert near.z / near.w == pytest.approx(0.0, abs=1e-6) and far.z / far.w == pytest.approx(1.0, abs=1e-5)
    edge = p @ f32vec4(2, 1, 1, 1)                                     # 90 degrees, aspect 2
    assert edge.x / edge.w == pytest.approx(1.0) and edge.y / edge.w == pytest.approx(1.0)
    p = f32mat4.perspective(60, 1.0, 0.5, 50)
    top = p @ f32vec4(0, math.tan(math.radians(30)) * 10, 10, 1)
    assert top.y / top.w == pytest.approx(1.0, abs=1e-5) and top.w == pytest.approx(10)


def test_the_two_projections_disagree_on_the_depth_range():
    """As in the engine: perspective gives z in [0, 1] (needs glClipControl(ZERO_TO_ONE)), the
    orthographic one [-1, 1] (GL's default). Pinned until it is settled which one is meant."""
    o = f32mat4.orthographic(0, 0, 1, 1, 1, 10)
    p = f32mat4.perspective(90, 1, 1, 10)
    assert (o @ f32vec3(0, 0, 1)).z == pytest.approx(-1)
    near = p @ f32vec4(0, 0, 1, 1)
    assert near.z / near.w == pytest.approx(0)


def test_degenerate_projections_raise():
    with pytest.raises(ValueError):
        f32mat4.orthographic(0, 0, 0, 1, 0, 1)
    with pytest.raises(ValueError):
        f32mat4.orthographic(0, 0, 1, 1, 5, 5)
    with pytest.raises(ValueError):
        f32mat4.perspective(90, 0, 1, 10)
    with pytest.raises(ValueError):
        f32mat4.perspective(90, 1, 10, 10)


# in place and unary ----------------------------------------------------------------------------

@pytest.mark.parametrize("cls,n", ARITHMETIC)
def test_unary_operators(cls, n):
    v = cls(*[(-1) ** i * (i + 1) for i in range(n)])
    assert tuple(-v) == tuple(-x for x in v) and tuple(abs(v)) == tuple(abs(x) for x in v)
    copy = +v
    assert copy == v and copy is not v


@pytest.mark.parametrize("cls,n", ARITHMETIC)
def test_in_place_operators_write_nothing_on_failure(cls, n):
    v = cls(*range(1, n + 1))
    before = tuple(v)
    with pytest.raises(ZeroDivisionError):
        v /= cls(*[1] * (n - 1), 0)
    assert tuple(v) == before
    with pytest.raises(TypeError):
        v += "x"
    assert tuple(v) == before
    v += v                                                             # aliasing is fine
    assert tuple(v) == tuple(2 * x for x in before)


def test_a_rect_corner_moves_in_place_through_its_property():
    r = f32rect(1, 2, 3, 4)
    r.xy += 1                                                          # get a copy, add, set it back
    assert tuple(r) == (2, 3, 3, 4)


@pytest.mark.parametrize("cls,n", TYPES)
def test_components_are_assignable_by_index(cls, n):
    v = cls()
    v[n - 1] = 7
    v[0] = 2.5
    assert v[n - 1] == 7 and v[0] == 2.5
    with pytest.raises(IndexError):
        v[n] = 1
    with pytest.raises(TypeError):
        v[0] = "x"
    with pytest.raises(TypeError):
        del v[0]


def test_a_matrix_composes_in_place():
    rng = random.Random(7)
    a, b = random_matrix(rng), random_matrix(rng)
    want, alias = a @ b, a
    a @= b
    assert a is alias and close(a, want, 1e-6)
    with pytest.raises(TypeError):
        a @= 2


# quaternions -----------------------------------------------------------------------------------

def test_quaternions_compose_turn_and_invert_like_the_reference():
    rng = random.Random(8)
    for _ in range(200):
        p, q = unit_quat(rng), unit_quat(rng)
        a, b = f32quat(*p), f32quat(*q)
        assert close(a * b, qmul(p, q), 1e-6)
        v = [rng.uniform(-5, 5) for _ in range(3)]
        assert close(a @ f32vec3(*v), rotate(p, v), 1e-5)
        assert close((a * b) @ f32vec3(*v), a @ (b @ f32vec3(*v)), 1e-4)        # b first, then a
        assert close(~a * a, (0, 0, 0, 1), 1e-6) and close(~a, a.conjugate(), 1e-6)
        assert f32quat.dot(a, a) == pytest.approx(1, abs=1e-6) and a.length == pytest.approx(1, abs=1e-6)
    alias = a
    a *= b
    assert a is alias
    big = f32quat(0, 0, 3, 4)
    assert big.length == 5 and close(big.normalized(), (0, 0, 0.6, 0.8)) and close(~big * big, (0, 0, 0, 1))
    assert tuple(-big) == (0, 0, -3, -4) and close((-a) @ f32vec3(1, 2, 3), a @ f32vec3(1, 2, 3), 1e-5)
    with pytest.raises(ValueError):
        ~f32quat(0, 0, 0, 0)
    with pytest.raises(ValueError):
        f32quat(0, 0, 0, 0).normalized()
    with pytest.raises(TypeError):
        a * 2
    with pytest.raises(TypeError):
        a @ f32vec4()


def test_quaternions_agree_with_the_matrices_they_make():
    rng = random.Random(9)
    one, zero = f32vec3(1, 1, 1), f32vec3()
    for _ in range(100):
        a, b = f32quat(*unit_quat(rng)), f32quat(*unit_quat(rng))
        ma, mb = (f32mat4.scale_rotate_translate(one, q, zero) for q in (a, b))
        assert close(f32mat4.scale_rotate_translate(one, a * b, zero), ma @ mb, 1e-5)
        v = f32vec3(*(rng.uniform(-5, 5) for _ in range(3)))
        assert close(a @ v, ma @ v, 1e-5)
        s = f32vec3(*(rng.uniform(0.2, 4) for _ in range(3)))
        back = f32quat.from_mat4(f32mat4.scale_rotate_translate(s, a, f32vec3(3, 2, 1)))
        assert close(back @ v, a @ v, 1e-4)                            # the same turn, either sign


def test_axis_angle_turns_about_the_axis_by_the_angle():
    q = f32quat.axis_angle(f32vec3(0, 0, 2), math.pi / 2)             # the axis needs no unit length
    assert close(q @ f32vec3(1, 0, 0), (0, 1, 0)) and close(q @ f32vec3(0, 0, 5), (0, 0, 5))
    rng = random.Random(10)
    for _ in range(100):
        axis = [rng.uniform(-1, 1) for _ in range(3)]
        angle = rng.uniform(-math.pi, math.pi)
        q = f32quat.axis_angle(f32vec3(*axis), angle)
        assert q.length == pytest.approx(1, abs=1e-6)
        assert close(q @ f32vec3(*axis), axis, 1e-5)                   # the axis stays
        n = math.sqrt(sum(c * c for c in axis))
        s = math.sin(angle / 2)
        assert close(q, [c / n * s for c in axis] + [math.cos(angle / 2)], 1e-5)
    with pytest.raises(ValueError):
        f32quat.axis_angle(f32vec3(), 1)


def test_from_to_takes_the_shortest_rotation_between_directions():
    rng = random.Random(11)
    for _ in range(200):
        a = [rng.uniform(-1, 1) for _ in range(3)]
        b = [rng.uniform(-1, 1) for _ in range(3)]
        q = f32quat.from_to(f32vec3(*a), f32vec3(*b))
        nb = math.sqrt(sum(c * c for c in b))
        na = math.sqrt(sum(c * c for c in a))
        assert close(q @ f32vec3(*(c / na for c in a)), [c / nb for c in b], 1e-4)
    x = f32vec3(1, 0, 0)
    assert close(f32quat.from_to(x, x), (0, 0, 0, 1))
    half = f32quat.from_to(x, f32vec3(-3, 0, 0))                       # opposite: half a turn
    assert close(half @ x, (-1, 0, 0), 1e-6) and half.length == pytest.approx(1)
    with pytest.raises(ValueError):
        f32quat.from_to(f32vec3(), x)


def test_look_at_points_plus_z_forward_and_keeps_up_up():
    rng = random.Random(12)
    for _ in range(200):
        forward = [rng.uniform(-1, 1) for _ in range(3)]
        q = f32quat.look_at(f32vec3(*forward))
        n = math.sqrt(sum(c * c for c in forward))
        assert close(q.dir_z, [c / n for c in forward], 1e-5)
        assert abs(q.dir_x.y) < 1e-5                                    # no roll: x stays level
        assert q.dir_y.y >= -1e-6                                       # up stays up
    q = f32quat.look_at(f32vec3(1, 0, 0), f32vec3(0, 0, 1))
    assert close(q.dir_z, (1, 0, 0)) and close(q.dir_y, (0, 0, 1))
    assert f32quat.look_at(f32vec3(0, 0, 1)) == f32quat()
    with pytest.raises(ValueError, match="parallel"):
        f32quat.look_at(f32vec3(0, 3, 0))


def test_a_quaternion_lerp_is_spherical_on_the_shortest_arc():
    rng = random.Random(13)
    for _ in range(100):
        a, b = f32quat(*unit_quat(rng)), f32quat(*unit_quat(rng))
        assert close(f32quat.lerp(a, b, 0), a, 1e-5)
        end = f32quat.lerp(a, b, 1)
        assert close(end, b, 1e-5) or close(end, -b, 1e-5)
        whole = math.acos(min(1.0, abs(f32quat.dot(a, b))))
        for t in (0.25, 0.5, 0.75):
            mid = f32quat.lerp(a, b, t)
            assert mid.length == pytest.approx(1, abs=1e-5)
            assert math.acos(min(1.0, abs(f32quat.dot(a, mid)))) == pytest.approx(whole * t, abs=1e-3)
    a = f32quat()
    assert close(f32quat.lerp(a, f32quat(0, 0, 1e-5, 1).normalized(), 0.5), f32quat(0, 0, 5e-6, 1), 1e-6)   # near: nlerp
    with pytest.raises(TypeError):
        f32quat.lerp(a, a)


# lengths, products, determinants ---------------------------------------------------------------

@pytest.mark.parametrize("cls,n", ARITHMETIC)
def test_length_normalized_and_dot(cls, n):
    rng = random.Random(14)
    for _ in range(50):
        p = [rng.uniform(-10, 10) for _ in range(n)]
        v = cls(*p)
        length = math.sqrt(sum(f32(c) ** 2 for c in p))
        assert v.length == pytest.approx(length, rel=1e-6)
        assert close(v.normalized(), [f32(c) / length for c in p], 1e-6) and v.normalized().length == pytest.approx(1, abs=1e-6)
        q = [rng.uniform(-10, 10) for _ in range(n)]
        assert cls.dot(v, cls(*q)) == pytest.approx(sum(f32(a) * f32(b) for a, b in zip(p, q)), rel=1e-9, abs=1e-9)
        assert cls.dot(v, v) == pytest.approx(v.length ** 2, rel=1e-9)
    with pytest.raises(ValueError):
        cls().normalized()
    with pytest.raises(TypeError):
        cls.dot(cls(), [0.0] * n)


def test_cross_follows_the_right_handed_formula():
    x, y, z = f32vec3(1, 0, 0), f32vec3(0, 1, 0), f32vec3(0, 0, 1)
    assert f32vec3.cross(x, y) == z and f32vec3.cross(y, z) == x and f32vec3.cross(z, x) == y
    assert f32vec3.cross(y, x) == -z
    rng = random.Random(15)
    for _ in range(100):
        a = f32vec3(*(rng.uniform(-5, 5) for _ in range(3)))
        b = f32vec3(*(rng.uniform(-5, 5) for _ in range(3)))
        c = f32vec3.cross(a, b)
        assert abs(f32vec3.dot(c, a)) < 1e-3 and abs(f32vec3.dot(c, b)) < 1e-3       # normal to both
        cosine = f32vec3.dot(a, b) / (a.length * b.length)
        assert c.length == pytest.approx(a.length * b.length * math.sqrt(max(0.0, 1 - cosine ** 2)), rel=1e-4, abs=1e-4)
    with pytest.raises(TypeError):
        f32vec3.cross(x, f32vec4())


def test_det_and_transposed():
    assert f32mat4().det == 1 and f32mat4(m11=0).det == 0
    srt = f32mat4.scale_rotate_translate(f32vec3(2, -3, 4), f32quat.axis_angle(f32vec3(1, 2, 3), 0.7), f32vec3(5, 6, 7))
    assert srt.det == pytest.approx(-24, rel=1e-5)                     # the scales' product; a mirror flips the sign
    rng = random.Random(16)
    for _ in range(50):
        a, b = random_matrix(rng), random_matrix(rng)
        assert (a @ b).det == pytest.approx(a.det * b.det, rel=1e-3, abs=1e-3)
        t = a.transposed()
        assert rows(t) == [list(col) for col in zip(*rows(a))] and t.transposed() == a
        assert t.det == pytest.approx(a.det, rel=1e-5, abs=1e-5)
        if abs(a.det) > 1e-2:
            assert (~a).det == pytest.approx(1 / a.det, rel=1e-3)
    turn = f32mat4.scale_rotate_translate(f32vec3(1, 1, 1), f32quat(*unit_quat(rng)), f32vec3())
    assert close(turn.transposed(), ~turn, 1e-5)                      # a pure turn: its transpose is its inverse


# int32 types and contagion ---------------------------------------------------------------------

from jora.math import i32rect, i32vec2, i32vec3, i32vec4  # noqa: E402

INTS = [(i32vec2, f32vec2, 2), (i32vec3, f32vec3, 3), (i32vec4, f32vec4, 4)]


@pytest.mark.parametrize("cls,twin,n", INTS)
def test_int_vectors_are_packed_int32_with_integer_arithmetic(cls, twin, n):
    a, b = cls(*range(7, 7 + n)), cls(*[-3] * n)
    view = memoryview(a)
    assert (view.format, view.shape, view.nbytes) == ("i", (n,), 4 * n) and list(view) == list(a)
    assert all(type(c) is int for c in a) and len(a) == n
    pa = list(range(7, 7 + n))
    assert tuple(a + b) == tuple(x - 3 for x in pa) and tuple(a * b) == tuple(x * -3 for x in pa)
    assert tuple(a // b) == tuple(x // -3 for x in pa) and tuple(a % b) == tuple(x % -3 for x in pa)   # Python's floor
    assert tuple(-a) == tuple(-x for x in pa) and tuple(abs(b)) == (3,) * n and +a == a and +a is not a
    assert cls.dot(a, b) == sum(-3 * x for x in pa)
    alias = a
    a += 1
    a //= 2
    assert a is alias and tuple(a) == tuple((x + 1) // 2 for x in pa)
    a[0] = -5
    assert a[0] == -5
    with pytest.raises(TypeError):
        a[0] = 1.5
    with pytest.raises(ZeroDivisionError):
        a // cls()
    with pytest.raises(TypeError):
        hash(a)


@pytest.mark.parametrize("cls,twin,n", INTS)
def test_floats_and_true_division_infect_ints(cls, twin, n):
    a = cls(*range(1, n + 1))
    pa = list(range(1, n + 1))
    for value, want in ((a / 2, [x / 2 for x in pa]), (2 / a, [2 / x for x in pa]), (a + 0.5, [x + 0.5 for x in pa]),
                        (0.5 * a, [x * 0.5 for x in pa]), (a - twin(*[0.25] * n), [x - 0.25 for x in pa]),
                        (twin(*[0.25] * n) + a, [x + 0.25 for x in pa]), (a // 0.5, [x // 0.5 for x in pa]),
                        (twin(*[7] * n) % a, [7 % x for x in pa]), (a / cls(*[2] * n), [x / 2 for x in pa])):
        assert type(value) is twin and close(value, want)
    alias = a
    a += 0.5                                                           # cannot hold a float: a new f32 value
    assert type(a) is twin and a is not alias and tuple(alias) == tuple(pa)
    f = twin(*pa)
    f += cls(*[1] * n)                                                 # the float side stays in place
    assert tuple(f) == tuple(x + 1 for x in pa)
    assert cls(*pa) == twin(*pa) and twin(*pa) == cls(*pa) and cls(*pa) != twin(*[x + 0.5 for x in pa])
    with pytest.raises(TypeError):
        a + "x"


def test_int_results_stay_in_the_int32_range():
    top = i32vec2(2 ** 31 - 1, 0)
    with pytest.raises(OverflowError):
        top + 1
    with pytest.raises(OverflowError):
        top * 2
    with pytest.raises(OverflowError):
        -i32vec2(-(2 ** 31), 0)
    with pytest.raises(OverflowError):
        i32vec2(2 ** 31, 0)
    with pytest.raises(OverflowError):
        i32vec2() + 2 ** 40                                            # the scalar must be an int32 too
    assert tuple(top - 1) == (2 ** 31 - 2, -1)


def test_an_int_rect_has_its_corner_and_size_as_int_vectors():
    r = i32rect(1, 2, 3, 4)
    assert type(r.xy) is i32vec2 and tuple(r.wh) == (3, 4) and repr(r) == "i32rect(1, 2, 3, 4)"
    r.xy = (5, 6)
    r.wh = i32vec2(7, 8)
    assert tuple(r) == (5, 6, 7, 8) and r == i32rect(5, 6, 7, 8) and r.copy() is not r
    with pytest.raises(TypeError):
        r.xy = (1.5, 2)
    assert repr(i32vec3(1, -2, 3)) == "i32vec3(1, -2, 3)" and i32vec4(w=4).w == 4


def test_float_vectors_floor_divide_and_modulo_like_python_floats():
    v = f32vec2(7.5, -7.5)
    assert tuple(v // 2) == (7.5 // 2, -7.5 // 2) and tuple(v % 2) == (7.5 % 2, -7.5 % 2)
    assert tuple(10 // f32vec2(3, -3)) == (10 // 3, 10 // -3) and tuple(10 % f32vec2(3, -3)) == (10 % 3.0, 10 % -3.0)
    with pytest.raises(ZeroDivisionError):
        v % 0


# float64 ---------------------------------------------------------------------------------------

from jora.math import f64vec2, f64vec3, f64vec4  # noqa: E402

F64 = [(f64vec2, f32vec2, 2), (f64vec3, f32vec3, 3), (f64vec4, f32vec4, 4)]


@pytest.mark.parametrize("cls,f32,n", F64)
def test_f64_vectors_are_packed_float64_and_keep_what_float32_loses(cls, f32, n):
    v = cls(*[1e6 + 0.1 * (i + 1) for i in range(n)])
    view = memoryview(v)
    assert (view.format, view.itemsize, view.shape, view.nbytes) == ("d", 8, (n,), 8 * n)
    assert list(v) == [1e6 + 0.1 * (i + 1) for i in range(n)]                 # exact: a double each
    assert list(f32(*v)) != list(v)                                            # float32 rounds them off
    assert bytes(view) == struct.pack(f"{n}d", *v) and len(v) == n
    with pytest.raises(TypeError):
        hash(v)
    assert repr(cls(*[0.1] * n)) == f"{cls.__name__}(" + ", ".join(["0.1"] * n) + ")"   # the shortest exact text


@pytest.mark.parametrize("cls,f32,n", F64)
def test_f64_arithmetic_is_component_wise_and_never_mixes_with_float32(cls, f32, n):
    a, b = cls(*range(1, n + 1)), cls(*range(2, n + 2))
    pa, pb = list(range(1, n + 1)), list(range(2, n + 2))
    assert list(a + b) == [x + y for x, y in zip(pa, pb)] and list(a - 1) == [x - 1 for x in pa]
    assert list(a * b) == [x * y for x, y in zip(pa, pb)] and list(a / b) == [x / y for x, y in zip(pa, pb)]
    assert list(2 / a) == [2 / x for x in pa] and list(a // 2) == [x // 2 for x in pa] and list(a % 2) == [x % 2 for x in pa]
    assert list(-a) == [-x for x in pa] and +a == a and +a is not a and list(abs(-a)) == pa
    alias = a
    a += b
    assert a is alias and list(a) == [x + y for x, y in zip(pa, pb)]
    with pytest.raises(TypeError):
        a + f32(*pa)                                                           # crossing is explicit
    with pytest.raises(TypeError):
        f32(*pa) + a
    with pytest.raises(ZeroDivisionError):
        a / cls()
    assert (a == f32(*a)) is False


@pytest.mark.parametrize("cls,f32,n", F64)
def test_f64_methods_match_python_floats(cls, f32, n):
    rng = random.Random(21)
    for _ in range(50):
        p = [rng.uniform(-1e4, 1e4) for _ in range(n)]
        q = [rng.uniform(-1e4, 1e4) for _ in range(n)]
        v, w = cls(*p), cls(*q)
        assert v.length == pytest.approx(math.sqrt(sum(c * c for c in p)), rel=1e-15)
        assert cls.dot(v, w) == pytest.approx(sum(a * b for a, b in zip(p, q)), rel=1e-12, abs=1e-6)
        assert list(cls.lerp(v, w, 0.25)) == pytest.approx([a + (b - a) * 0.25 for a, b in zip(p, q)], rel=1e-15)
        assert list(cls.min(v, w)) == [min(a, b) for a, b in zip(p, q)] and list(cls.max(v, w)) == [max(a, b) for a, b in zip(p, q)]
        assert v.normalized().length == pytest.approx(1.0, rel=1e-15)
    lo, hi = cls(*[-1.0] * n), cls(*[1.0] * n)
    assert list(cls.clamp(cls(*[(-1) ** i * 5.0 for i in range(n)]), lo, hi)) == [(-1) ** i * 1.0 for i in range(n)]
    with pytest.raises(ValueError):
        cls().normalized()
    with pytest.raises(TypeError):
        cls.dot(cls(), f32())


def test_f64_cross_and_angle():
    x, y, z = f64vec3(1, 0, 0), f64vec3(0, 1, 0), f64vec3(0, 0, 1)
    assert f64vec3.cross(x, y) == z and f64vec3.cross(y, x) == -z
    assert f64vec2(1, 0).angle == pytest.approx(math.pi / 2) and f64vec2(0, 1).angle == 0.0


@pytest.mark.parametrize("cls,f32,n", F64)
def test_a_value_crosses_precisions_only_by_a_constructor(cls, f32, n):
    p = [1e6 + 0.1 * (i + 1) for i in range(n)]
    wide = cls(*p)
    narrow = f32(wide)                                                         # float64 -> float32: rounded
    assert type(narrow) is f32 and list(narrow) == list(f32(*p))
    back = cls(narrow)                                                         # float32 -> float64: exact
    assert type(back) is cls and list(back) == list(narrow)
    ints = {2: i32vec2, 3: i32vec3, 4: i32vec4}[n](*range(n))
    assert list(f32(ints)) == list(range(n))                                   # the int twin too
    with pytest.raises(TypeError):
        cls([0.0] * n)                                                         # a list is no vector
    with pytest.raises(TypeError):
        cls({2: f64vec3, 3: f64vec4, 4: f64vec2}[n]())                         # nor another size
    v = cls(y=2)
    v.x = 1.5
    assert v[0] == 1.5 and v.y == 2.0


@pytest.mark.parametrize("v2,v3,v4", [(f32vec2, f32vec3, f32vec4), (f64vec2, f64vec3, f64vec4)])
def test_plane_cross_quarter_turns_and_xy(v2, v3, v4):
    a, b = v2(3, 1), v2(1, 2)
    assert v2.cross(a, b) == 5 and v2.cross(b, a) == -5 and v2.cross(a, a) == 0   # + when b is counter-clockwise of a
    assert a.left == v2(-1, 3) and a.right == v2(1, -3) and a.left.left == -a
    assert v2.dot(a, a.left) == 0 and v2.cross(a, a.left) > 0
    assert type(v3(1, 2, 3).xy) is v2 and v3(1, 2, 3).xy == v2(1, 2) and v4(1, 2, 3, 4).xy == v2(1, 2)
    with pytest.raises(TypeError):
        v2.cross(a, v3())


def test_every_type_copies_deep_copies_and_pickles_by_value():
    import copy
    import pickle
    values = [f32vec2(1, 2), f32vec3(1, 2, 3), f32vec4(1, 2, 3, 4), f64vec2(0.1, 1e6 + 0.1), f64vec3(1, 2, 3),
              f64vec4(1, 2, 3, 4), i32vec2(1, -2), i32vec3(1, 2, 3), i32vec4(1, 2, 3, 4), f32quat(0, 0, 0, 1),
              f32rect(1, 2, 3, 4), i32rect(1, 2, 3, 4), f32mat4(m12=3, m43=5)]
    for v in values:
        for again in (copy.copy(v), copy.deepcopy(v), pickle.loads(pickle.dumps(v))):
            assert type(again) is type(v) and again == v and again is not v and list(again) == list(v)
    box = {"at": [f64vec2(1, 2)]}
    deep = copy.deepcopy(box)
    deep["at"][0].x = 9
    assert box["at"][0].x == 1                                         # a deep copy owns its vectors


def test_the_c_api_capsule_is_there_for_other_modules():
    assert type(m._C_API).__name__ == "PyCapsule"


# scalars ---------------------------------------------------------------------------------------

def test_log2i_is_exact_at_any_size():
    assert [m.log2i(v) for v in (1, 2, 3, 4, 255, 256)] == [0, 1, 1, 2, 7, 8]
    for k in range(1, 200):
        assert m.log2i(2 ** k) == k and m.log2i(2 ** k - 1) == k - 1 and m.log2i(2 ** k + 1) == k


def test_the_engines_log2i_was_off_for_large_ints_and_crashed_below_one():
    assert int(math.log2(2 ** 53 - 1 + 0.5)) == 53                   # the engine's formula
    assert m.log2i(2 ** 53 - 1) == 52
    for bad in (0, -1, -(2 ** 70)):
        with pytest.raises(ValueError):
            m.log2i(bad)
    with pytest.raises(TypeError):
        m.log2i(3.5)


def test_the_trigonometry_helpers():
    assert m.tan_deg(45) == pytest.approx(1) and m.tan_rad(math.pi / 4) == pytest.approx(1)
    assert m.cot_deg(45) == pytest.approx(1) and m.cot_rad(math.pi / 4) == pytest.approx(1)
    assert m.sin_deg(30) == pytest.approx(0.5) and m.cos_deg(60) == pytest.approx(0.5)
    assert m.radians(180) == pytest.approx(math.pi)
    assert m.sin_rad(math.pi / 2) == pytest.approx(1) and m.cos_rad(0) == 1
    for d in range(-720, 721, 7):
        assert m.sin_deg(d) == pytest.approx(math.sin(math.radians(d)), abs=1e-12)
    with pytest.raises(TypeError):
        m.sin_deg("x")


def test_methods_read_their_arguments_like_python_functions():
    u, v = f32vec3(1, 2, 3), f32vec3(4, 5, 6)
    with pytest.raises(TypeError, match=r"dot\(\) takes exactly 2 arguments \(1 given\)"):
        f32vec3.dot(u)
    with pytest.raises(TypeError, match=r"lerp\(\) argument 2 must be f32vec3"):
        f32vec3.lerp(u, f32vec4(), 0.5)
    with pytest.raises(TypeError):
        f32vec2.lerp(f32vec2(), f32vec2(), "half")
    with pytest.raises(TypeError, match=r"perspective\(\) takes exactly 4 arguments \(5 given\)"):
        f32mat4.perspective(1, 2, 3, 4, 5)
    with pytest.raises(TypeError):
        f32mat4.orthographic(0, 0, 1, 1, 0, "far")
    with pytest.raises(TypeError, match=r"scale_rotate_translate\(\) argument 2 must be f32quat"):
        f32mat4.scale_rotate_translate(u, v, u)
    assert f32vec3.lerp(u, v, 1) == v and f32mat4.perspective(90.0, 1, 1, 10) == f32mat4.perspective(90, 1.0, 1, 10)
