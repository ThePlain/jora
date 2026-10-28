"""jora.gl: OpenGL 4.5 DSA rendering layer (buffers, geometry, MDI queues, pipelines, textures,
surfaces). Every GL enum is a plain int; bulk data goes in and out through the buffer protocol."""

from collections.abc import Buffer as _Bytes, Iterable, Iterator, Sequence
from typing import Any, ClassVar, Final, final, overload

_Value = float | int | Sequence[float] | Sequence[int] | _Bytes

# context ------------------------------------------------------------------------------------------

def load(loader: object = None, /) -> tuple[int, int]:
    """Load GL from the current context; it must be 4.5 core. Returns (major, minor). `loader` is
    a capsule of a proc-address function named "jora.loader", as jora.glfw.LOADER; without one,
    glad looks the functions up itself."""
def loaded() -> bool: ...
def unload() -> None:
    """Forget the context before destroying it: later deallocations touch no GL."""
def error() -> int: ...
def viewport(x: int, y: int, w: int, h: int, /) -> None: ...
@overload
def clear_color(color: _Bytes, /) -> None:
    """One colour: 4 float32 (a jora.math.f32vec4)."""
@overload
def clear_color(r: float, g: float, b: float, a: float = 1.0, /) -> None: ...
def clear(mask: int, /) -> None: ...
def enable(cap: int, /) -> None: ...
def disable(cap: int, /) -> None: ...
def depth_func(func: int, /) -> None: ...
def memory_barrier(bits: int, /) -> None: ...
def finish() -> None: ...
def blend_func(src: int, dst: int, /) -> None: ...
def polygon_mode(face: int, mode: int, /) -> None: ...
def polygon_offset(factor: float, units: float, /) -> None: ...
def logic_op(op: int, /) -> None: ...
def stencil_func(func: int, ref: int, mask: int, /) -> None: ...
def stencil_op(fail: int, zfail: int, zpass: int, /) -> None: ...
def read_pixels(x: int, y: int, w: int, h: int, format: int = ..., type: int = ..., /) -> bytes:
    """Pixels of the read framebuffer, rows bottom up, packed."""

FLOAT16: Final[int]
FLOAT32: Final[int]
FLOAT64: Final[int]
INT8: Final[int]
UINT8: Final[int]
INT16: Final[int]
UINT16: Final[int]
INT32: Final[int]
UINT32: Final[int]
UINT64: Final[int]
NO_ERROR: Final[int]
DEPTH_TEST: Final[int]
STENCIL_TEST: Final[int]
CULL_FACE: Final[int]
BLEND: Final[int]
SCISSOR_TEST: Final[int]
COLOR_BUFFER_BIT: Final[int]
DEPTH_BUFFER_BIT: Final[int]
STENCIL_BUFFER_BIT: Final[int]
NEVER: Final[int]
LESS: Final[int]
EQUAL: Final[int]
LEQUAL: Final[int]
GREATER: Final[int]
NOTEQUAL: Final[int]
GEQUAL: Final[int]
ALWAYS: Final[int]
RED: Final[int]
RG: Final[int]
RGB: Final[int]
RGBA: Final[int]
BGRA: Final[int]
DEPTH_COMPONENT: Final[int]
UNSIGNED_BYTE: Final[int]
UNSIGNED_INT: Final[int]
FLOAT: Final[int]
SHADER_STORAGE_BARRIER_BIT: Final[int]
CLIENT_MAPPED_BUFFER_BARRIER_BIT: Final[int]
ALL_BARRIER_BITS: Final[int]
ZERO: Final[int]
ONE: Final[int]
SRC_COLOR: Final[int]
ONE_MINUS_SRC_COLOR: Final[int]
DST_COLOR: Final[int]
ONE_MINUS_DST_COLOR: Final[int]
SRC_ALPHA: Final[int]
ONE_MINUS_SRC_ALPHA: Final[int]
DST_ALPHA: Final[int]
ONE_MINUS_DST_ALPHA: Final[int]
FRONT: Final[int]
BACK: Final[int]
FRONT_AND_BACK: Final[int]
POINT: Final[int]
LINE: Final[int]
FILL: Final[int]
POLYGON_OFFSET_POINT: Final[int]
POLYGON_OFFSET_LINE: Final[int]
POLYGON_OFFSET_FILL: Final[int]
COLOR_LOGIC_OP: Final[int]
COPY: Final[int]
INVERT: Final[int]
XOR: Final[int]
KEEP: Final[int]
REPLACE: Final[int]
INCR: Final[int]
DECR: Final[int]

# records ------------------------------------------------------------------------------------------

@final
class Attribute:
    """One packed record field: `size` values of `type` (FLOAT32, UINT8, ...), no padding."""
    def __new__(cls, name: str, type: int, size: int = 1, normalize: bool = False, remap: bool = False) -> Attribute: ...
    @property
    def name(self) -> str: ...
    @property
    def type(self) -> int: ...
    @property
    def size(self) -> int: ...
    @property
    def normalize(self) -> bool: ...
    @property
    def remap(self) -> bool: ...
    @property
    def stride(self) -> int: ...
    def enable(self, array: int, binding: int, divisor: int, index: int, offset: int) -> None:
        """Wire into a vertex array: integer formats unless `remap`, floats as floats."""

@final
class Row:
    """A capsule over one record of a mapped Buffer: its attributes are the fields. row.field takes
    a number (size 1), `size` numbers, or a bytes-like of exactly the field's stride; it reads a
    number or a tuple. The record's bytes through the buffer protocol."""
    def __getattr__(self, name: str, /) -> Any: ...
    def __setattr__(self, name: str, value: _Value, /) -> None: ...
    def __buffer__(self, flags: int, /) -> memoryview: ...

@final
class Buffer:
    """Immutable GL storage of `capacity` records of `format`. Mapped, it is its memory as unsigned
    bytes through the buffer protocol, and buffer[i] is a Row (persistent mapping only)."""
    READ: ClassVar[int]
    WRITE: ClassVar[int]
    PERSISTENT: ClassVar[int]
    COHERENT: ClassVar[int]
    INVALIDATE_RANGE: ClassVar[int]
    INVALIDATE_BUFFER: ClassVar[int]
    FLUSH_EXPLICIT: ClassVar[int]
    UNSYNCHRONIZED: ClassVar[int]
    DYNAMIC: ClassVar[int]
    CLIENT: ClassVar[int]
    ARRAY: ClassVar[int]
    ATOMIC_COUNTER: ClassVar[int]
    COPY_READ: ClassVar[int]
    COPY_WRITE: ClassVar[int]
    DISPATCH_INDIRECT: ClassVar[int]
    DRAW_INDIRECT: ClassVar[int]
    ELEMENT_ARRAY: ClassVar[int]
    PIXEL_PACK: ClassVar[int]
    PIXEL_UNPACK: ClassVar[int]
    QUERY: ClassVar[int]
    SHADER_STORAGE: ClassVar[int]
    TEXTURE: ClassVar[int]
    TRANSFORM_FEEDBACK: ClassVar[int]
    UNIFORM: ClassVar[int]
    def __new__(cls, alias: str = "", target: int = ..., format: Iterable[Attribute] | None = None,
                flags: int = ..., capacity: int = 0, mapped: bool = False) -> Buffer: ...
    @property
    def alias(self) -> str: ...
    @property
    def format(self) -> tuple[Attribute, ...]: ...
    @property
    def target(self) -> int: ...
    @property
    def flags(self) -> int: ...
    @property
    def capacity(self) -> int: ...
    @property
    def stride(self) -> int: ...
    @property
    def length(self) -> int: ...
    @property
    def object(self) -> int: ...
    @property
    def mapped(self) -> bool: ...
    def update(self, offset: int, data: _Bytes, /) -> None:
        """Upload bytes at a byte offset (DYNAMIC storage)."""
    def attach(self, point: int = -1, /) -> None: ...
    def detach(self, point: int = -1, /) -> None: ...
    def offset(self, name: str, /) -> int:
        """Byte offset of a field in a record."""
    def __len__(self) -> int: ...
    def __getitem__(self, index: int, /) -> Row: ...
    def __setitem__(self, index: int, record: _Bytes, /) -> None: ...
    def __iter__(self) -> Iterator[Row]: ...
    def __buffer__(self, flags: int, /) -> memoryview: ...

# geometry -----------------------------------------------------------------------------------------

@final
class Segment:
    def __new__(cls, vertex_count: int, vertex_base: int, index_count: int, index_base: int) -> Segment: ...
    @property
    def vertex_count(self) -> int: ...
    @property
    def vertex_base(self) -> int: ...
    @property
    def index_count(self) -> int: ...
    @property
    def index_base(self) -> int: ...
    def __len__(self) -> int: ...
    def __getitem__(self, index: int, /) -> int: ...
    def __iter__(self) -> Iterator[int]: ...

_Segment = Segment

@final
class Geometry:
    """Segments laid one after another in one vertex buffer and an optional index buffer."""
    Segment: ClassVar[type[Segment]]
    UBYTE: ClassVar[int]
    USHORT: ClassVar[int]
    UINT: ClassVar[int]
    POINTS: ClassVar[int]
    LINE_STRIP: ClassVar[int]
    LINE_LOOP: ClassVar[int]
    LINES: ClassVar[int]
    TRIANGLE_STRIP: ClassVar[int]
    TRIANGLE_FAN: ClassVar[int]
    TRIANGLES: ClassVar[int]
    LINES_ADJACENCY: ClassVar[int]
    LINE_STRIP_ADJACENCY: ClassVar[int]
    TRIANGLES_ADJACENCY: ClassVar[int]
    TRIANGLE_STRIP_ADJACENCY: ClassVar[int]
    PATCHES: ClassVar[int]
    def __new__(cls, alias: str = "", vertices: Buffer | None = None, indices: Buffer | None = None,
                primitive: int = ..., type: int = ...) -> Geometry: ...
    @property
    def alias(self) -> str: ...
    @property
    def vertices(self) -> Buffer: ...
    @property
    def indices(self) -> Buffer | None: ...
    @property
    def primitive(self) -> int: ...
    @property
    def type(self) -> int: ...
    @property
    def segments(self) -> dict[str, _Segment]: ...
    @property
    def vertices_size(self) -> int: ...
    @property
    def vertices_used(self) -> int: ...
    @property
    def indices_size(self) -> int: ...
    @property
    def indices_used(self) -> int: ...
    def has_segment(self, name: str, /) -> bool: ...
    def get_segment(self, name: str, /) -> _Segment | None: ...
    def add_segment(self, name: str, vertices: _Bytes | None = None, indices: _Bytes | None = None) -> None:
        """Lay a new segment after the used part, or rewrite an existing one in place."""

@final
class Queue:
    """Plain multi-draw-indirect queue: one command a draw. The shader's row of `instance` is
    gl_BaseInstanceARB + gl_InstanceID."""
    def __new__(cls, alias: str = "", geometry: Geometry | None = None, format: Iterable[Attribute] | None = None,
                capacity: int = 0, instances: int = 0) -> Queue: ...
    @property
    def alias(self) -> str: ...
    @property
    def geometry(self) -> Geometry: ...
    @property
    def format(self) -> tuple[Attribute, ...]: ...
    @property
    def command(self) -> Buffer: ...
    @property
    def instance(self) -> Buffer | None: ...
    @property
    def capacity(self) -> int: ...
    @property
    def room(self) -> int: ...
    @property
    def commands(self) -> int: ...
    @property
    def instances(self) -> int: ...
    @property
    def handle(self) -> int: ...
    def draw(self, segment: str, instances: int = 1) -> int:
        """One indirect command; returns its first instance row."""
    def execute(self) -> None: ...
    def reset(self) -> None: ...
    def attach(self, point: int = 0, /) -> None: ...
    def detach(self, point: int = 0, /) -> None: ...

# programs -----------------------------------------------------------------------------------------

@final
class Shader:
    COMPUTE: ClassVar[int]
    VERTEX: ClassVar[int]
    TESS_CONTROL: ClassVar[int]
    TESS_EVALUATION: ClassVar[int]
    GEOMETRY: ClassVar[int]
    FRAGMENT: ClassVar[int]
    def __new__(cls, alias: str = "", target: int = ..., source: str = "") -> Shader: ...
    @property
    def alias(self) -> str: ...
    @property
    def source(self) -> str: ...
    @property
    def target(self) -> int: ...
    @property
    def object(self) -> int: ...
    def upload(self) -> None: ...
    def unload(self) -> None: ...

@final
class Pipeline:
    def __new__(cls, alias: str = "") -> Pipeline: ...
    @property
    def alias(self) -> str: ...
    @property
    def stages(self) -> dict[int, Shader]: ...
    @property
    def object(self) -> int: ...
    @property
    def gpu_name(self) -> str: ...
    def attach_shader(self, shader: Shader, /) -> None: ...
    def detach_shader(self, shader: Shader, /) -> None: ...
    def reset(self) -> None: ...
    def attach(self) -> None: ...
    def detach(self) -> None: ...

# textures -----------------------------------------------------------------------------------------

class Texture:
    TEXTURE_1D: ClassVar[int]
    TEXTURE_2D: ClassVar[int]
    TEXTURE_3D: ClassVar[int]
    TEXTURE_1D_ARRAY: ClassVar[int]
    TEXTURE_2D_ARRAY: ClassVar[int]
    TEXTURE_CUBE_MAP: ClassVar[int]
    NEAREST: ClassVar[int]
    LINEAR: ClassVar[int]
    NEAREST_MIPMAP_NEAREST: ClassVar[int]
    LINEAR_MIPMAP_NEAREST: ClassVar[int]
    NEAREST_MIPMAP_LINEAR: ClassVar[int]
    LINEAR_MIPMAP_LINEAR: ClassVar[int]
    CLAMP: ClassVar[int]
    REPEAT: ClassVar[int]
    RED: ClassVar[int]
    RG: ClassVar[int]
    RGB: ClassVar[int]
    BGR: ClassVar[int]
    RGBA: ClassVar[int]
    DEPTH_COMPONENT: ClassVar[int]
    STENCIL_INDEX: ClassVar[int]
    BYTE: ClassVar[int]
    UNSIGNED_BYTE: ClassVar[int]
    SHORT: ClassVar[int]
    UNSIGNED_SHORT: ClassVar[int]
    INT: ClassVar[int]
    UNSIGNED_INT: ClassVar[int]
    FLOAT: ClassVar[int]
    DOUBLE: ClassVar[int]
    UNSIGNED_BYTE_332: ClassVar[int]
    UNSIGNED_BYTE_233_REV: ClassVar[int]
    UNSIGNED_SHORT_565: ClassVar[int]
    UNSIGNED_SHORT_565_REV: ClassVar[int]
    UNSIGNED_SHORT_4444: ClassVar[int]
    UNSIGNED_SHORT_4444_REV: ClassVar[int]
    UNSIGNED_SHORT_5551: ClassVar[int]
    UNSIGNED_SHORT_1555_REV: ClassVar[int]
    UNSIGNED_INT_8888: ClassVar[int]
    UNSIGNED_INT_8888_REV: ClassVar[int]
    UNSIGNED_INT_1010102: ClassVar[int]
    UNSIGNED_INT_2101010_REV: ClassVar[int]
    R8: ClassVar[int]
    R8_SNORM: ClassVar[int]
    R16: ClassVar[int]
    R16_SNORM: ClassVar[int]
    RG8: ClassVar[int]
    RG8_SNORM: ClassVar[int]
    RG16: ClassVar[int]
    RG16_SNORM: ClassVar[int]
    R3_G3_B2: ClassVar[int]
    RGB4: ClassVar[int]
    RGB5: ClassVar[int]
    RGB8: ClassVar[int]
    RGB8_SNORM: ClassVar[int]
    RGB10: ClassVar[int]
    RGB12: ClassVar[int]
    RGB16_SNORM: ClassVar[int]
    RGBA2: ClassVar[int]
    RGBA4: ClassVar[int]
    RGB5_A1: ClassVar[int]
    RGBA8: ClassVar[int]
    RGBA8_SNORM: ClassVar[int]
    RGB10_A2: ClassVar[int]
    RGB10_A2UI: ClassVar[int]
    RGBA12: ClassVar[int]
    RGBA16: ClassVar[int]
    SRGB8: ClassVar[int]
    SRGB8_ALPHA8: ClassVar[int]
    R16F: ClassVar[int]
    RG16F: ClassVar[int]
    RGB16F: ClassVar[int]
    RGBA16F: ClassVar[int]
    R32F: ClassVar[int]
    RG32F: ClassVar[int]
    RGB32F: ClassVar[int]
    RGBA32F: ClassVar[int]
    R11F_G11F_B10F: ClassVar[int]
    RGB9_E5: ClassVar[int]
    R8I: ClassVar[int]
    R8UI: ClassVar[int]
    R16I: ClassVar[int]
    R16UI: ClassVar[int]
    R32I: ClassVar[int]
    R32UI: ClassVar[int]
    RG8I: ClassVar[int]
    RG8UI: ClassVar[int]
    RG16I: ClassVar[int]
    RG16UI: ClassVar[int]
    RG32I: ClassVar[int]
    RG32UI: ClassVar[int]
    RGB8I: ClassVar[int]
    RGB8UI: ClassVar[int]
    RGB16I: ClassVar[int]
    RGB16UI: ClassVar[int]
    RGB32I: ClassVar[int]
    RGB32UI: ClassVar[int]
    RGBA8I: ClassVar[int]
    RGBA8UI: ClassVar[int]
    RGBA16I: ClassVar[int]
    RGBA16UI: ClassVar[int]
    RGBA32I: ClassVar[int]
    RGBA32UI: ClassVar[int]
    DEPTH_COMPONENT32F: ClassVar[int]
    DEPTH_COMPONENT24: ClassVar[int]
    DEPTH_COMPONENT16: ClassVar[int]
    DEPTH32F_STENCIL8: ClassVar[int]
    DEPTH24_STENCIL8: ClassVar[int]
    STENCIL_INDEX8: ClassVar[int]
    def __new__(cls, alias: str = "", target: int = ..., size_x: int = 0, size_y: int = 0, size_z: int = 0,
                wrap_x: int = ..., wrap_y: int = ..., wrap_z: int = ..., filter: int = ..., layers: int = 0,
                levels: int = 0, format: int = ..., sized: int = ..., type: int = ..., bindless: bool = False) -> Texture: ...
    @property
    def alias(self) -> str: ...
    @property
    def target(self) -> int: ...
    @property
    def size_x(self) -> int: ...
    @property
    def size_y(self) -> int: ...
    @property
    def size_z(self) -> int: ...
    @property
    def wrap_x(self) -> int: ...
    @property
    def wrap_y(self) -> int: ...
    @property
    def wrap_z(self) -> int: ...
    @property
    def filter(self) -> int: ...
    @property
    def layers(self) -> int: ...
    @property
    def levels(self) -> int: ...
    @property
    def format(self) -> int: ...
    @property
    def sized(self) -> int: ...
    @property
    def type(self) -> int: ...
    @property
    def bindless(self) -> bool: ...
    @property
    def resident(self) -> bool: ...
    @property
    def object(self) -> int: ...
    @property
    def handle(self) -> int:
        """Bindless handle; 0 without ARB_bindless_texture and for stencil formats."""
    @property
    def gpu_name(self) -> str: ...
    def update(self, level: int, x: int, y: int, z: int, w: int, h: int, d: int, format: int, type: int, data: _Bytes) -> None: ...
    def attach(self, binding: int, /) -> None: ...
    def detach(self, binding: int, /) -> None: ...

class Atlas(Texture):
    @property
    def tiles(self) -> dict[str, Any]: ...
    def has_tile(self, name: str, /) -> bool: ...
    def get_tile(self, name: str, /) -> Any | None: ...
    def set_tile(self, name: str, tile: Any, /) -> None: ...
    def del_tile(self, name: str, /) -> None: ...

class Font(Texture):
    @property
    def glyphs(self) -> dict[str, Any]: ...
    def has_glyph(self, name: str, /) -> bool: ...
    def get_glyph(self, name: str, /) -> Any | None: ...
    def set_glyph(self, name: str, glyph: Any, /) -> None: ...
    def del_glyph(self, name: str, /) -> None: ...

@final
class Surface:
    DRAW: ClassVar[int]
    READ: ClassVar[int]
    FRAMEBUFFER: ClassVar[int]
    def __new__(cls, alias: str = "", size_x: int = 0, size_y: int = 0, depth: Texture | None = None,
                layers: Iterable[Texture] | None = None) -> Surface: ...
    @property
    def alias(self) -> str: ...
    @property
    def depth(self) -> Texture: ...
    @property
    def layers(self) -> tuple[Texture, ...]: ...
    @property
    def size_x(self) -> int: ...
    @property
    def size_y(self) -> int: ...
    @property
    def object(self) -> int: ...
    def attach(self, target: int = ..., /) -> None: ...
    def detach(self, target: int = ..., /) -> None: ...
