"""jora.miniaudio: miniaudio 0.11 playback, ma_engine and ma_sound. Handles are objects (Engine,
Sound, SoundGroup, Listener); factories are module functions (create_engine, create_sound, ...).

miniaudio errors raise Error (its ma_result in .code). No Python runs on the audio thread: a sound
that reaches its end shows up in Engine.ended(). An engine may read files through a Python
loader(path) -> bytes-like (None: no such file); its exception is raised by the next call that
loads. Paths are UTF-8 everywhere. Blocking calls (starting the device, loading, mixing offline)
release the GIL.

Sounds and groups hold their engine; Engine.destroy() takes them down first."""

from collections.abc import Buffer, Callable, Sequence
from typing import Any, Final, final

from jora.math import f32vec3, i32vec3

_Vec3 = f32vec3 | i32vec3 | Sequence[float]
_Loader = Callable[[str], Buffer | None]

VERSION: Final[str]

SOUND_FLAG_STREAM: Final[int]
SOUND_FLAG_DECODE: Final[int]
SOUND_FLAG_ASYNC: Final[int]
SOUND_FLAG_WAIT_INIT: Final[int]
SOUND_FLAG_UNKNOWN_LENGTH: Final[int]
SOUND_FLAG_LOOPING: Final[int]
SOUND_FLAG_NO_DEFAULT_ATTACHMENT: Final[int]
SOUND_FLAG_NO_PITCH: Final[int]
SOUND_FLAG_NO_SPATIALIZATION: Final[int]
PAN_MODE_BALANCE: Final[int]
PAN_MODE_PAN: Final[int]
ATTENUATION_MODEL_NONE: Final[int]
ATTENUATION_MODEL_INVERSE: Final[int]
ATTENUATION_MODEL_LINEAR: Final[int]
ATTENUATION_MODEL_EXPONENTIAL: Final[int]
POSITIONING_ABSOLUTE: Final[int]
POSITIONING_RELATIVE: Final[int]
FORMAT_UNKNOWN: Final[int]
FORMAT_U8: Final[int]
FORMAT_S16: Final[int]
FORMAT_S24: Final[int]
FORMAT_S32: Final[int]
FORMAT_F32: Final[int]
LISTENER_INDEX_CLOSEST: Final[int]
MAX_LISTENERS: Final[int]

class Error(RuntimeError):
    code: int

@final
class Engine:
    """A ma_engine: device, resource manager, mixer."""
    volume: float
    gain_db: float
    time_in_pcm_frames: int
    time_in_milliseconds: int
    @property
    def channels(self) -> int: ...
    @property
    def sample_rate(self) -> int: ...
    @property
    def listener_count(self) -> int: ...
    @property
    def loader(self) -> _Loader | None: ...
    @property
    def alive(self) -> bool: ...
    def start(self) -> None: ...
    def stop(self) -> None: ...
    def destroy(self) -> None:
        """Its sounds and groups first; they stay as dead objects."""
    def play_sound(self, path: str, group: SoundGroup | None = None) -> None:
        """Fire and forget."""
    def read_pcm_frames(self, frame_count: int, /) -> bytes:
        """The next frames mixed, interleaved float32; for an engine made with no_device=True."""
    def ended(self) -> tuple[Sound, ...]:
        """The sounds that reached their end since the last call."""
    def find_closest_listener(self, position: _Vec3, /) -> int: ...
    def listener(self, index: int, /) -> Listener: ...

@final
class Listener:
    """A listener of an engine."""
    position: f32vec3
    direction: f32vec3
    velocity: f32vec3
    world_up: f32vec3
    cone: tuple[float, float, float]
    """(inner_angle, outer_angle, outer_gain), radians."""
    enabled: bool
    @property
    def index(self) -> int: ...
    @property
    def engine(self) -> Engine: ...

class _Playback:
    volume: float
    pan: float
    pan_mode: int
    pitch: float
    spatialization_enabled: bool
    pinned_listener_index: int
    position: f32vec3
    direction: f32vec3
    velocity: f32vec3
    attenuation_model: int
    positioning: int
    rolloff: float
    min_gain: float
    max_gain: float
    min_distance: float
    max_distance: float
    cone: tuple[float, float, float]
    """(inner_angle, outer_angle, outer_gain), radians."""
    doppler_factor: float
    directional_attenuation_factor: float
    data: Any
    @property
    def listener_index(self) -> int: ...
    @property
    def direction_to_listener(self) -> f32vec3: ...
    @property
    def current_fade_volume(self) -> float: ...
    @property
    def playing(self) -> bool: ...
    @property
    def time_in_pcm_frames(self) -> int: ...
    @property
    def time_in_milliseconds(self) -> int: ...
    @property
    def engine(self) -> Engine: ...
    @property
    def group(self) -> SoundGroup | None: ...
    @property
    def alive(self) -> bool: ...
    def start(self) -> None: ...
    def stop(self) -> None: ...
    def destroy(self) -> None: ...
    def stop_with_fade_in_pcm_frames(self, length: int, /) -> None: ...
    def stop_with_fade_in_milliseconds(self, length: int, /) -> None: ...
    def reset_start_time(self) -> None: ...
    def reset_stop_time(self) -> None: ...
    def reset_fade(self) -> None: ...
    def reset_stop_time_and_fade(self) -> None: ...
    def set_fade_in_pcm_frames(self, volume_begin: float, volume_end: float, length: int, /) -> None: ...
    def set_fade_in_milliseconds(self, volume_begin: float, volume_end: float, length: int, /) -> None: ...
    def set_fade_start_in_pcm_frames(self, volume_begin: float, volume_end: float, length: int, start_time: int, /) -> None: ...
    def set_fade_start_in_milliseconds(self, volume_begin: float, volume_end: float, length: int, start_time: int, /) -> None: ...
    def set_start_time_in_pcm_frames(self, time: int, /) -> None:
        """Engine time."""
    def set_start_time_in_milliseconds(self, time: int, /) -> None: ...
    def set_stop_time_in_pcm_frames(self, time: int, /) -> None: ...
    def set_stop_time_in_milliseconds(self, time: int, /) -> None: ...
    def set_stop_time_with_fade_in_pcm_frames(self, time: int, fade_length: int, /) -> None: ...
    def set_stop_time_with_fade_in_milliseconds(self, time: int, fade_length: int, /) -> None: ...

@final
class Sound(_Playback):
    """A ma_sound."""
    looping: bool
    @property
    def at_end(self) -> bool: ...
    @property
    def cursor_in_pcm_frames(self) -> int: ...
    @property
    def length_in_pcm_frames(self) -> int: ...
    @property
    def cursor_in_seconds(self) -> float: ...
    @property
    def length_in_seconds(self) -> float: ...
    @property
    def data_format(self) -> tuple[int, int, int]:
        """(format, channels, sample_rate)."""
    def seek_to_pcm_frame(self, frame: int, /) -> None: ...
    def seek_to_second(self, second: float, /) -> None: ...

@final
class SoundGroup(_Playback):
    """A ma_sound_group: sounds mixed together."""

def create_engine(
    channels: int = 0,
    sample_rate: int = 0,
    listener_count: int = 1,
    period_size_in_frames: int = 0,
    period_size_in_milliseconds: int = 0,
    gain_smooth_time_in_frames: int = 0,
    gain_smooth_time_in_milliseconds: int = 0,
    default_volume_smooth_time_in_pcm_frames: int = 0,
    no_auto_start: bool = False,
    no_device: bool = False,
    loader: _Loader | None = None,
) -> Engine:
    """ma_engine_config's fields; no_device needs channels and sample_rate."""

def create_sound(engine: Engine, path: str, flags: int = 0, group: SoundGroup | None = None) -> Sound: ...
def create_sound_from_pcm(
    engine: Engine,
    data: Buffer,
    channels: int,
    sample_rate: int = 0,
    flags: int = 0,
    group: SoundGroup | None = None,
    format: int | None = None,
) -> Sound:
    """Plays a copy of `data`, interleaved frames; the format from the buffer ('B', 'h', 'i', 'f')
    unless given; sample_rate 0 is the engine's."""
def copy_sound(sound: Sound, flags: int = 0, group: SoundGroup | None = None) -> Sound:
    """Shares the data a file sound was loaded into (not a streamed one)."""
def create_sound_group(engine: Engine, flags: int = 0, parent: SoundGroup | None = None) -> SoundGroup: ...
