"""jora.gl on a real hidden GL 4.5 context (skipped where there is none). No numpy: data goes in as
`array`/`struct`/bytes through the buffer protocol."""

from __future__ import annotations

import array
import gc
import os
import struct
import sys

import pytest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "bin"))

from jora import gl, glfw  # noqa: E402
from jora import math as jmath  # noqa: E402
from jora.gl import Atlas, Attribute, Buffer, Font, Geometry, Pipeline, Queue, Segment, Shader, Surface, Texture  # noqa: E402


@pytest.fixture(scope="module")
def context():
    glfw.init()
    glfw.window_hint(glfw.VISIBLE, glfw.FALSE)
    glfw.window_hint(glfw.CONTEXT_VERSION_MAJOR, 4)
    glfw.window_hint(glfw.CONTEXT_VERSION_MINOR, 5)
    glfw.window_hint(glfw.OPENGL_PROFILE, glfw.OPENGL_CORE_PROFILE)
    try:
        window = glfw.create_window(64, 64, "jora.gl test")
    except glfw.Error:
        glfw.terminate()
        pytest.skip("no GL 4.5 context here")
    window.make_context_current()
    assert gl.load(glfw.LOADER) >= (4, 5)
    yield
    gc.collect()
    assert gl.error() == gl.NO_ERROR
    gl.unload()
    window.destroy()
    glfw.terminate()


def floats(*v: float) -> bytes:
    return array.array("f", v).tobytes()


def uints(*v: int) -> bytes:
    return array.array("I", v).tobytes()


VERTEX = [Attribute("position", gl.FLOAT32, 3, False, True), Attribute("normal", gl.FLOAT32, 3, False, True)]


# without a context ------------------------------------------------------------------------------

def test_an_attribute_knows_its_stride_without_numpy():
    assert Attribute("p", gl.FLOAT32, 3).stride == 12
    assert Attribute("h", gl.FLOAT16, 4).stride == 8
    assert Attribute("u", gl.UINT64, 1).stride == 8
    assert Attribute("p", gl.FLOAT32, 3) == Attribute("p", gl.FLOAT32, 3)
    assert Attribute("p", gl.FLOAT32, 3) != Attribute("p", gl.FLOAT32, 3, True)
    with pytest.raises(ValueError):
        Attribute("x", 12345, 1)
    with pytest.raises(ValueError):
        Attribute("x", gl.FLOAT32, 0)


def test_segments_are_values_that_unpack_like_tuples():
    s = Segment(3, 1, 6, 2)
    assert tuple(s) == (3, 1, 6, 2)
    assert s == Segment(vertex_count=3, vertex_base=1, index_count=6, index_base=2)
    assert Geometry.Segment is Segment


# buffers ---------------------------------------------------------------------------------------

def test_a_buffer_lays_packed_records_from_its_format(context):
    b = Buffer(alias="v", target=Buffer.ARRAY, format=VERTEX, flags=Buffer.WRITE | Buffer.DYNAMIC, capacity=10)
    assert (b.stride, b.length, b.capacity, len(b)) == (24, 240, 10, 10)
    assert b.offset("position") == 0 and b.offset("normal") == 12
    assert b.object and not b.mapped
    with pytest.raises(BufferError):
        memoryview(b)
    with pytest.raises(RuntimeError):
        b[0]


def test_a_persistent_mapped_buffer_is_its_memory_through_the_buffer_protocol(context):
    fmt = [Attribute("place", gl.FLOAT32, 4), Attribute("id", gl.UINT32, 1), Attribute("h", gl.FLOAT16, 2),
           Attribute("s", gl.INT8, 2), Attribute("big", gl.UINT64, 1)]
    b = Buffer(alias="rows", target=Buffer.SHADER_STORAGE, format=fmt, capacity=4, mapped=True,
               flags=Buffer.PERSISTENT | Buffer.WRITE | Buffer.COHERENT)
    assert b.stride == 16 + 4 + 4 + 2 + 8
    row = b[1]
    row.place = (1.0, 2.0, 3.0, 4.0)
    row.id = 7
    row.h = (0.5, -2.0)
    row.s = [-128, 127]
    row.big = 2**63 + 5
    assert row.place == (1.0, 2.0, 3.0, 4.0) and row.id == 7 and row.h == (0.5, -2.0)
    assert row.s == (-128, 127) and row.big == 2**63 + 5
    assert dir(row) == sorted(("place", "id", "h", "s", "big"))
    view = memoryview(b)
    assert view.nbytes == b.length and not view.readonly
    assert struct.unpack_from("<4fI", view, b.stride) == (1.0, 2.0, 3.0, 4.0, 7)
    assert bytes(memoryview(row)) == bytes(view[b.stride:2 * b.stride])
    b[1].place = floats(9, 8, 7, 6)                                # raw bytes of exactly the field
    assert b[1].place == (9.0, 8.0, 7.0, 6.0)
    b[2] = b[1]                                                        # a whole record from a bytes-like
    assert b[2].big == 2**63 + 5
    b[-1].id = 3
    assert b[3].id == 3


def test_a_row_is_only_its_fields(context):
    b = Buffer(format=[Attribute("index", gl.UINT32, 1)], capacity=2, mapped=True,
               flags=Buffer.PERSISTENT | Buffer.WRITE | Buffer.COHERENT)
    b[1].index = 42
    assert b[1].index == 42
    with pytest.raises(AttributeError):
        b[1].buffer
    with pytest.raises(AttributeError):
        b[1].other = 1


def test_a_field_takes_only_values_that_fit_and_writes_nothing_otherwise(context):
    b = Buffer(format=[Attribute("c", gl.UINT8, 3), Attribute("f", gl.FLOAT32, 2)], capacity=1, mapped=True,
               flags=Buffer.PERSISTENT | Buffer.WRITE | Buffer.COHERENT)
    b[0].c = (1, 2, 3)
    with pytest.raises(OverflowError):
        b[0].c = (4, 5, 256)
    assert b[0].c == (1, 2, 3)
    with pytest.raises(ValueError):
        b[0].c = (1, 2)
    with pytest.raises(ValueError):
        b[0].f = floats(1, 2, 3)
    with pytest.raises(TypeError):
        b[0].f = "ab"
    with pytest.raises(AttributeError):
        b[0].missing
    with pytest.raises(IndexError):
        b[1]


def test_update_uploads_into_dynamic_storage_within_bounds(context):
    b = Buffer(format=[Attribute("i", gl.UINT32, 1)], flags=Buffer.WRITE | Buffer.DYNAMIC, capacity=4)
    b.update(4, uints(1, 2, 3))
    with pytest.raises(ValueError):
        b.update(8, uints(1, 2, 3))
    fixed = Buffer(format=[Attribute("i", gl.UINT32, 1)], capacity=4)
    with pytest.raises(RuntimeError):
        fixed.update(0, uints(1))


def test_a_buffer_binds_by_point_for_indexed_targets_and_plainly_otherwise(context):
    ssbo = Buffer(target=Buffer.SHADER_STORAGE, format=[Attribute("i", gl.UINT32, 1)], capacity=1)
    ssbo.attach(3)
    ssbo.detach(3)
    with pytest.raises(ValueError):
        ssbo.attach()
    vbo = Buffer(target=Buffer.ARRAY, format=[Attribute("i", gl.UINT32, 1)], capacity=1)
    vbo.attach()
    vbo.detach()
    with pytest.raises(ValueError):
        vbo.attach(0)
    assert gl.error() == gl.NO_ERROR


# geometry and queues ---------------------------------------------------------------------------

def geometry(vertices: int = 8, indices: int = 12) -> Geometry:
    vb = Buffer(alias="gv", target=Buffer.ARRAY, format=VERTEX, flags=Buffer.WRITE | Buffer.DYNAMIC, capacity=vertices)
    ib = Buffer(alias="gi", target=Buffer.ELEMENT_ARRAY, format=[Attribute("i", gl.UINT32, 1)],
                flags=Buffer.WRITE | Buffer.DYNAMIC, capacity=indices)
    return Geometry(alias="g", vertices=vb, indices=ib)


def test_segments_are_laid_one_after_another_and_rewritten_in_place(context):
    g = geometry()
    g.add_segment("a", floats(*[0] * 18), uints(0, 1, 2))
    g.add_segment("b", floats(*[0] * 12), uints(0, 1, 1, 0, 1, 1))
    assert g.get_segment("a") == Segment(3, 0, 3, 0)
    assert g.get_segment("b") == Segment(2, 3, 6, 3)
    assert g.get_segment("c") is None and not g.has_segment("c")
    g.add_segment("a", floats(*[1] * 18), uints(2, 1, 0))
    assert (g.vertices_used, g.indices_used) == (5, 9)                # a rewrite takes no more room
    g.segments["view"] = Segment(5, 0, 2, 7)                          # a view of what is there
    assert g.get_segment("view").index_base == 7


def test_a_segment_must_fit_and_be_whole_records(context):
    g = geometry(vertices=2, indices=3)
    with pytest.raises(ValueError):
        g.add_segment("x", b"\0" * 25, None)
    with pytest.raises(OverflowError):
        g.add_segment("x", floats(*[0] * 18), None)
    with pytest.raises(OverflowError):
        g.add_segment("x", None, uints(0, 1, 2, 3))
    with pytest.raises(ValueError):                                    # index records must match the type
        Geometry(vertices=g.vertices, indices=g.indices, type=Geometry.USHORT)


def test_every_draw_is_one_indirect_command_nothing_batched(context):
    g = geometry()
    g.add_segment("a", floats(*[0] * 18), uints(0, 1, 2))
    g.add_segment("b", floats(*[0] * 12), uints(0, 1, 1, 0, 1, 1))
    q = Queue(alias="q", geometry=g, format=[Attribute("tint", gl.FLOAT32, 4)], capacity=4, instances=10)
    assert q.room == 10 and q.command.stride == 20 and q.instance.capacity == 10
    assert q.draw("b", 3) == 0
    assert q.draw("a") == 3
    assert q.draw("b", 2) == 4
    cmd = memoryview(q.command).cast("I")
    assert list(cmd[:15]) == [6, 3, 3, 3, 0, 3, 1, 0, 0, 3, 6, 2, 3, 3, 4]
    assert q.command[2].instance_basis == 4
    assert (q.commands, q.instances) == (3, 6)
    q.reset()
    assert (q.commands, q.instances) == (0, 0)


def test_a_queue_refuses_unknown_segments_and_overflow(context):
    g = geometry()
    g.add_segment("a", floats(*[0] * 18), uints(0, 1, 2))
    q = Queue(geometry=g, format=[Attribute("tint", gl.FLOAT32, 4)], capacity=2, instances=3)
    with pytest.raises(RuntimeError):
        q.draw("nope")
    with pytest.raises(OverflowError):
        q.draw("a", 4)
    q.draw("a", 2)
    q.draw("a", 1)
    with pytest.raises(OverflowError):
        q.draw("a")
    with pytest.raises(ValueError):
        Queue(geometry=g, capacity=0)
    assert Queue(geometry=g, capacity=1).instance is None


def test_calls_take_keywords_and_refuse_bad_arguments(context):
    g = geometry()
    g.add_segment(name="a", indices=uints(0, 1, 2), vertices=floats(*[0] * 18))
    q = Queue(geometry=g, format=[Attribute("tint", gl.FLOAT32, 4)], capacity=4, instances=8)
    assert q.draw("a") == 0 and q.draw("a", 2) == 1 and q.draw(segment="a", instances=3) == 3 and q.draw("a", instances=1) == 6
    with pytest.raises(TypeError, match="missing required argument 'segment'"):
        q.draw()
    with pytest.raises(TypeError, match="unexpected keyword argument 'count'"):
        q.draw("a", count=1)
    with pytest.raises(TypeError, match="multiple values for argument 'segment'"):
        q.draw("a", segment="a")
    with pytest.raises(TypeError, match="at most 2 arguments"):
        q.draw("a", 1, 2)
    with pytest.raises(TypeError):
        q.draw("a", "many")
    with pytest.raises(TypeError, match="at most 1 arguments"):
        q.attach(0, 1)
    with pytest.raises(TypeError):
        g.add_segment(b"a")
    with pytest.raises(TypeError):
        g.vertices.update(0)
    t = Texture(size_x=2, size_y=2, levels=1)
    t.update(level=0, x=0, y=0, z=0, w=2, h=2, d=1, format=Texture.RGBA, type=Texture.UNSIGNED_BYTE, data=bytes(16))
    with pytest.raises(TypeError, match="missing required argument 'data'"):
        t.update(0, 0, 0, 0, 2, 2, 1, Texture.RGBA, Texture.UNSIGNED_BYTE)
    with pytest.raises(TypeError):
        gl.clear("all")
    with pytest.raises(OverflowError):
        gl.enable(-1)
    with pytest.raises(TypeError, match="exactly 4 arguments"):
        gl.viewport(0, 0, 64)
    with pytest.raises(TypeError, match="r, g, b"):
        gl.clear_color(0, 0)
    with pytest.raises(TypeError, match="4 float32"):
        gl.clear_color(jmath.f32vec3(0.5, 0.5, 0.5))                    # one colour is four floats
    gl.clear_color(0.5, 0.5, 0.5)
    gl.clear_color(jmath.f32vec4(0.5, 0.5, 0.5, 1.0))
    assert gl.error() == gl.NO_ERROR


# programs --------------------------------------------------------------------------------------

def test_a_shader_that_fails_to_link_raises_with_its_log(context):
    with pytest.raises(RuntimeError, match="broken"):
        Shader(alias="broken", target=Shader.FRAGMENT, source="#version 450\nvoid main() { nonsense; }")


def test_a_pipeline_holds_one_program_a_stage(context):
    vs = Shader(target=Shader.VERTEX, source=VS)
    fs = Shader(target=Shader.FRAGMENT, source=FS)
    p = Pipeline(alias="p")
    assert p.gpu_name == "Pipeline:p"
    p.attach_shader(vs)
    p.attach_shader(fs)
    assert p.stages == {Shader.VERTEX: vs, Shader.FRAGMENT: fs}
    p.detach_shader(fs)
    assert list(p.stages) == [Shader.VERTEX]
    p.reset()
    assert p.stages == {}


# textures and surfaces -------------------------------------------------------------------------

def test_a_texture_gets_a_full_mip_chain_and_a_resident_handle_on_request(context):
    t = Texture(alias="t", size_x=64, size_y=16, bindless=True)
    assert t.levels == 7 and t.object and t.gpu_name == "Texture:t"
    if t.handle:
        assert t.resident
    t.update(0, 0, 0, 0, 2, 2, 1, Texture.RGBA, Texture.UNSIGNED_BYTE, bytes(range(16)))
    h = Texture(size_x=3, size_y=3, levels=1, format=Texture.RED, sized=Texture.R32F, type=Texture.FLOAT)
    h.update(0, 0, 0, 0, 3, 3, 1, Texture.RED, Texture.FLOAT, floats(*range(9)))
    h.attach(2)
    h.detach(2)
    with pytest.raises(ValueError):
        Texture(size_x=0, size_y=4)
    assert gl.error() == gl.NO_ERROR


def test_an_atlas_keeps_its_tiles_and_a_font_its_glyphs(context):
    a = Atlas(alias="a", size_x=8, size_y=8)
    a.set_tile("grass", (0, 0, 4, 4))
    assert a.has_tile("grass") and a.get_tile("grass") == (0, 0, 4, 4) and a.get_tile("x") is None
    a.del_tile("grass")
    assert a.tiles == {} and isinstance(a, Texture)
    f = Font(alias="f", size_x=8, size_y=8)
    f.set_glyph("A", "glyph")
    assert f.glyphs == {"A": "glyph"} and repr(f).startswith("Font(")


def test_a_surface_draws_into_its_layers_over_a_depth_stencil_texture(context):
    color = Texture(size_x=16, size_y=16, levels=1)
    s = Surface(alias="s", size_x=16, size_y=16, layers=[color])
    assert s.depth.sized == Texture.DEPTH24_STENCIL8 and s.depth.handle == 0
    assert s.layers == (color,)
    s.attach(Surface.DRAW)
    s.detach(Surface.DRAW)
    with pytest.raises(ValueError):
        Surface(size_x=0, size_y=16)


# one real frame --------------------------------------------------------------------------------

VS = """#version 450
#extension GL_ARB_shader_draw_parameters : require
layout(location = 0) in vec2 pos;
layout(location = 1) in vec2 uv;
out gl_PerVertex { vec4 gl_Position; };
layout(location = 0) flat out uint which;
void main() { gl_Position = vec4(pos + 0.0 * uv, 0.0, 1.0); which = uint(gl_BaseInstanceARB + gl_InstanceID); }
"""
FS = """#version 450
layout(std430, binding = 0) readonly buffer Instances { vec4 tint[]; };
layout(location = 0) flat in uint which;
layout(location = 0) out vec4 color;
void main() { color = tint[which]; }
"""


def test_one_real_frame(context):
    fmt = [Attribute("pos", gl.FLOAT32, 2, False, True), Attribute("uv", gl.FLOAT32, 2, False, True)]
    vb = Buffer(alias="tri", target=Buffer.ARRAY, format=fmt, flags=Buffer.WRITE | Buffer.DYNAMIC, capacity=3)
    g = Geometry(alias="tri", vertices=vb)                                     # two attributes: the Arc case
    g.add_segment("tri", floats(-1, -1, 0, 0, 3, -1, 0, 0, -1, 3, 0, 0), None)
    q = Queue(alias="tri", geometry=g, format=[Attribute("tint", gl.FLOAT32, 4, False, True)], capacity=4)
    p = Pipeline(alias="flat")
    vs, fs = Shader(target=Shader.VERTEX, source=VS), Shader(target=Shader.FRAGMENT, source=FS)
    p.attach_shader(vs)
    p.attach_shader(fs)
    color = Texture(alias="rt", size_x=64, size_y=64, levels=1, filter=Texture.NEAREST)
    s = Surface(alias="rt", size_x=64, size_y=64, layers=[color])
    s.attach(Surface.DRAW)
    gl.viewport(0, 0, 64, 64)
    gl.clear_color(0.0, 0.0, 1.0, 1.0)
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT)
    p.attach()
    q.instance[q.draw("tri")].tint = (1.0, 0.0, 0.0, 1.0)                  # red, then green over it:
    q.instance[q.draw("tri")].tint = (0.0, 1.0, 0.0, 1.0)                  # the second command reads row 1
    q.attach(0)
    q.execute()
    q.detach(0)
    p.detach()
    gl.finish()
    s.attach(Surface.READ)
    assert gl.read_pixels(32, 32, 1, 1)[:3] == bytes((0, 255, 0))             # its own row, by instance_basis
    s.detach(Surface.FRAMEBUFFER)
    assert gl.error() == gl.NO_ERROR


# frame state -----------------------------------------------------------------------------------

def frame(tint, passes=1, setup=None):
    """A full-screen triangle drawn `passes` times over blue into a 64 x 64 target with a stencil,
    `setup` setting the frame state first; the middle pixel, RGB."""
    fmt = [Attribute("pos", gl.FLOAT32, 2, False, True), Attribute("uv", gl.FLOAT32, 2, False, True)]
    vb = Buffer(alias="tri", target=Buffer.ARRAY, format=fmt, flags=Buffer.WRITE | Buffer.DYNAMIC, capacity=3)
    g = Geometry(alias="tri", vertices=vb)
    g.add_segment("tri", floats(-1, -1, 0, 0, 3, -1, 0, 0, -1, 3, 0, 0), None)
    q = Queue(alias="tri", geometry=g, format=[Attribute("tint", gl.FLOAT32, 4, False, True)], capacity=4)
    p = Pipeline(alias="flat")
    vs, fs = Shader(target=Shader.VERTEX, source=VS), Shader(target=Shader.FRAGMENT, source=FS)
    p.attach_shader(vs)
    p.attach_shader(fs)
    color = Texture(alias="rt", size_x=64, size_y=64, levels=1, filter=Texture.NEAREST)
    s = Surface(alias="rt", size_x=64, size_y=64, layers=[color])
    s.attach(Surface.DRAW)
    gl.viewport(0, 0, 64, 64)
    gl.clear_color(0.0, 0.0, 1.0, 1.0)
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT | gl.STENCIL_BUFFER_BIT)
    if setup is not None:
        setup()
    p.attach()
    for _ in range(passes):
        q.instance[q.draw("tri")].tint = tint
    q.attach(0)
    q.execute()
    q.detach(0)
    p.detach()
    for cap in (gl.BLEND, gl.COLOR_LOGIC_OP, gl.STENCIL_TEST, gl.POLYGON_OFFSET_FILL):
        gl.disable(cap)
    gl.polygon_mode(gl.FRONT_AND_BACK, gl.FILL)
    gl.finish()
    s.attach(Surface.READ)
    pixel = gl.read_pixels(32, 32, 1, 1)[:3]
    s.detach(Surface.FRAMEBUFFER)
    assert gl.error() == gl.NO_ERROR
    return pixel


def test_blending_mixes_by_the_source_alpha(context):
    def blend():
        gl.enable(gl.BLEND)
        gl.blend_func(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA)
    r, g_, b = frame((1.0, 0.0, 0.0, 0.5), setup=blend)
    assert abs(r - 128) <= 1 and g_ == 0 and abs(b - 128) <= 1


def test_the_invert_logic_op_inverts_what_is_under_whatever_is_drawn(context):
    def invert():
        gl.enable(gl.COLOR_LOGIC_OP)
        gl.logic_op(gl.INVERT)
    assert frame((0.3, 0.6, 0.9, 1.0), setup=invert) == bytes((255, 255, 0))
    assert frame((0.3, 0.6, 0.9, 1.0), passes=2, setup=invert) == bytes((0, 0, 255))   # twice: back again


def test_the_stencil_lets_a_pixel_be_drawn_once(context):
    def once():
        gl.enable(gl.COLOR_LOGIC_OP)
        gl.logic_op(gl.INVERT)
        gl.enable(gl.STENCIL_TEST)
        gl.stencil_func(gl.EQUAL, 0, 0xFF)
        gl.stencil_op(gl.KEEP, gl.KEEP, gl.INCR)
    assert frame((0.3, 0.6, 0.9, 1.0), passes=2, setup=once) == bytes((255, 255, 0))   # inverted once only


def test_a_polygon_drawn_as_lines_leaves_its_inside(context):
    def lines():
        gl.polygon_mode(gl.FRONT_AND_BACK, gl.LINE)
        gl.enable(gl.POLYGON_OFFSET_FILL)
        gl.polygon_offset(-1.0, -1.0)
    assert frame((1.0, 0.0, 0.0, 1.0), setup=lines) == bytes((0, 0, 255))
    with pytest.raises(TypeError):
        gl.blend_func(gl.SRC_ALPHA)

