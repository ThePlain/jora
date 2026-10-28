"""jora.miniaudio: engines without a device mix on demand, so playback is checked sample by sample."""

import array
import gc
import io
import os
import sys
import time
import wave

import pytest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "bin"))

from jora import miniaudio as ma  # noqa: E402
from jora.math import f32vec3  # noqa: E402

RATE = 48000


def engine(**config):
    return ma.create_engine(channels=2, sample_rate=RATE, no_device=True, **config)


def mix(target, frames):
    return array.array("f", target.read_pcm_frames(frames))


def wav_bytes(frames=4800, channels=1, rate=RATE, value=16384):
    out = io.BytesIO()
    with wave.open(out, "wb") as file:
        file.setnchannels(channels)
        file.setsampwidth(2)
        file.setframerate(rate)
        file.writeframes(array.array("h", [value] * (frames * channels)).tobytes())
    return out.getvalue()


def tone(frames=480, value=0.5):
    return array.array("f", [value] * frames)


FLAT = ma.SOUND_FLAG_NO_SPATIALIZATION | ma.SOUND_FLAG_NO_PITCH      # sample-exact: no resampler latency


# engine --------------------------------------------------------------------------------------------

def test_module():
    assert ma.VERSION.startswith("0.11.")
    assert ma.MAX_LISTENERS >= 1 and ma.LISTENER_INDEX_CLOSEST == 255
    assert issubclass(ma.Error, RuntimeError)
    for kind in (ma.Engine, ma.Sound, ma.SoundGroup, ma.Listener):
        with pytest.raises(TypeError):
            kind()


def test_engine_config():
    e = engine(listener_count=2)
    assert (e.channels, e.sample_rate, e.listener_count) == (2, RATE, 2)
    assert e.alive and e.loader is None
    e.volume = 0.25
    assert e.volume == pytest.approx(0.25)
    e.gain_db = 0.0
    assert e.volume == pytest.approx(1.0)
    assert e.time_in_pcm_frames == 0
    playing = ma.create_sound_from_pcm(e, tone(), 1)
    playing.start()                                     # an empty graph reads nothing, its clock stays
    mix(e, 100)
    assert e.time_in_pcm_frames == 100
    e.time_in_pcm_frames = 0
    assert e.time_in_pcm_frames == 0
    e.time_in_milliseconds = 1000
    assert e.time_in_pcm_frames == RATE
    assert "Engine(" in repr(e)
    e.destroy()
    assert not e.alive and repr(e) == "Engine(destroyed)"
    with pytest.raises(RuntimeError):
        e.volume
    e.destroy()                                         # twice is fine


def test_engine_without_device_needs_format():
    with pytest.raises(ValueError):
        ma.create_engine(no_device=True)
    with pytest.raises(TypeError):
        ma.create_engine(channels=2, sample_rate=RATE, no_device=True, loader=42)


def test_silence():
    e = engine()
    out = mix(e, 256)
    assert len(out) == 512 and not any(out)


def test_listener():
    e = engine(listener_count=2)
    listener = e.listener(1)
    assert listener.index == 1 and listener.engine is e
    listener.position = (1, 2, 3)
    assert isinstance(listener.position, f32vec3)
    assert tuple(listener.position) == (1, 2, 3)
    listener.direction = f32vec3(0, 0, 1)
    assert tuple(listener.direction) == (0, 0, 1)
    listener.velocity = (0.5, 0, 0)
    assert tuple(listener.velocity) == (0.5, 0, 0)
    listener.world_up = (0, 1, 0)
    listener.cone = (1.0, 2.0, 0.5)
    assert listener.cone == pytest.approx((1.0, 2.0, 0.5))
    listener.enabled = False
    assert not listener.enabled
    listener.enabled = True
    e.listener(0).position = (100, 0, 0)
    assert e.find_closest_listener((2, 2, 3)) == 1
    with pytest.raises(IndexError):
        e.listener(2)
    with pytest.raises(TypeError):
        listener.position = (1, 2)
    with pytest.raises(AttributeError):
        del listener.position


# sounds --------------------------------------------------------------------------------------------

def test_pcm_sound_plays_and_ends():
    e = engine()
    sound = ma.create_sound_from_pcm(e, tone(480), 1, flags=FLAT)
    assert sound.length_in_pcm_frames == 480
    assert sound.data_format == (ma.FORMAT_F32, 1, RATE)
    assert not sound.playing and e.ended() == ()
    sound.start()
    assert sound.playing
    out = mix(e, 480)
    assert out[0] == pytest.approx(0.5) and out[1] == pytest.approx(0.5)
    assert out[-1] == pytest.approx(0.5)
    mix(e, 64)                                          # miniaudio sees the end on the next step,
    assert sound.at_end and sound.playing
    mix(e, 64)                                          # and stops it on the one after
    assert not sound.playing
    assert e.ended() == (sound,)
    assert e.ended() == ()                              # collected once
    assert not any(mix(e, 64))


def test_pcm_formats():
    e = engine()
    s16 = ma.create_sound_from_pcm(e, array.array("h", [16384] * 10), 1)
    assert s16.data_format[0] == ma.FORMAT_S16
    u8 = ma.create_sound_from_pcm(e, bytes(10), 2)
    assert u8.data_format[:2] == (ma.FORMAT_U8, 2) and u8.length_in_pcm_frames == 5
    raw = ma.create_sound_from_pcm(e, tone(8).tobytes(), 2, format=ma.FORMAT_F32, sample_rate=22050)
    assert raw.data_format == (ma.FORMAT_F32, 2, 22050) and raw.length_in_pcm_frames == 4
    with pytest.raises(ValueError):
        ma.create_sound_from_pcm(e, bytes(3), 2)        # not whole frames
    with pytest.raises(ValueError):
        ma.create_sound_from_pcm(e, array.array("d", [0.0]), 1)
    with pytest.raises(ValueError):
        ma.create_sound_from_pcm(e, bytes(4), 0)


def test_volume_pan_looping():
    e = engine()
    sound = ma.create_sound_from_pcm(e, tone(100), 1, flags=FLAT)
    sound.volume = 0.5
    sound.looping = True
    assert sound.looping and sound.volume == pytest.approx(0.5)
    sound.start()
    out = mix(e, 1000)
    assert out[-2] == pytest.approx(0.25)
    assert sound.playing and e.ended() == ()
    sound.pan = -1.0                                    # balance: right goes silent
    assert sound.pan_mode == ma.PAN_MODE_BALANCE
    out = mix(e, 100)
    assert out[-2] == pytest.approx(0.25) and out[-1] == pytest.approx(0.0)
    sound.stop()
    assert not sound.playing
    assert not any(mix(e, 32))


def test_seek_and_cursor():
    e = engine()
    data = array.array("f", [i / 1000 for i in range(1000)])
    sound = ma.create_sound_from_pcm(e, data, 1, flags=FLAT)
    sound.seek_to_pcm_frame(500)
    sound.start()
    out = mix(e, 10)
    assert out[0] == pytest.approx(0.5)
    assert sound.cursor_in_pcm_frames >= 510             # the data source runs ahead of what was mixed
    sound.seek_to_second(0.0)
    assert sound.cursor_in_pcm_frames == 0
    assert sound.length_in_seconds == pytest.approx(1000 / RATE)


def test_scheduled_start_and_fade():
    e = engine()
    sound = ma.create_sound_from_pcm(e, tone(4800, 1.0), 1, flags=FLAT)
    sound.set_start_time_in_pcm_frames(100)
    sound.start()
    out = mix(e, 200)
    assert out[2 * 50] == 0.0 and out[2 * 150] == pytest.approx(1.0)
    sound.set_fade_in_pcm_frames(1.0, 0.0, 100)
    out = mix(e, 200)
    assert out[2 * 199] == pytest.approx(0.0, abs=1e-6)
    assert sound.current_fade_volume == pytest.approx(0.0)


def test_spatial_properties():
    e = engine()
    sound = ma.create_sound_from_pcm(e, tone(), 1)
    assert sound.spatialization_enabled
    sound.position = (1, 2, 3)
    assert tuple(sound.position) == (1, 2, 3)
    sound.direction = (0, 0, -1)
    sound.velocity = f32vec3(1, 0, 0)
    assert tuple(sound.velocity) == (1, 0, 0)
    for name, value in [("rolloff", 2.0), ("min_gain", 0.1), ("max_gain", 0.9), ("min_distance", 2.0),
                        ("max_distance", 50.0), ("doppler_factor", 0.0), ("directional_attenuation_factor", 0.5),
                        ("pitch", 1.5)]:
        setattr(sound, name, value)
        assert getattr(sound, name) == pytest.approx(value), name
    sound.attenuation_model = ma.ATTENUATION_MODEL_LINEAR
    assert sound.attenuation_model == ma.ATTENUATION_MODEL_LINEAR
    sound.positioning = ma.POSITIONING_RELATIVE
    assert sound.positioning == ma.POSITIONING_RELATIVE
    sound.cone = (0.5, 1.0, 0.25)
    assert sound.cone == pytest.approx((0.5, 1.0, 0.25))
    sound.pinned_listener_index = 0
    assert sound.pinned_listener_index == 0
    sound.spatialization_enabled = False
    assert not sound.spatialization_enabled
    sound.data = {"tag": 1}
    assert sound.data == {"tag": 1}


def test_distance_attenuation():
    e = engine()
    near = ma.create_sound_from_pcm(e, tone(4800), 1)
    near.attenuation_model = ma.ATTENUATION_MODEL_LINEAR
    near.min_distance, near.max_distance = 1.0, 10.0
    near.position = (0, 0, -1)
    near.start()
    loud = max(abs(v) for v in mix(e, 2000))
    near.position = (0, 0, -9.5)
    mix(e, 2000)                                        # gain smoothing
    quiet = max(abs(v) for v in mix(e, 500))
    assert loud > 0.1 and quiet < loud / 4


# groups --------------------------------------------------------------------------------------------

def test_group():
    e = engine()
    group = ma.create_sound_group(e)
    sound = ma.create_sound_from_pcm(e, tone(4800), 1, flags=FLAT, group=group)
    assert sound.group is group and group.engine is e
    group.volume = 0.0
    sound.start()
    mix(e, 1000)
    assert not any(mix(e, 100))
    group.volume = 1.0
    mix(e, 1000)
    assert mix(e, 10)[0] == pytest.approx(0.5)
    child = ma.create_sound_group(e, parent=group)
    assert child.group is group
    assert not hasattr(group, "looping") and not hasattr(group, "seek_to_pcm_frame")
    group.destroy()                                     # its sounds play to nothing
    assert not group.alive and sound.alive
    with pytest.raises(RuntimeError, match="group"):
        group.volume = 1.0
    with pytest.raises(RuntimeError):
        ma.create_sound_from_pcm(e, tone(), 1, group=group)
    mix(e, 10)


def test_group_of_another_engine():
    a, b = engine(), engine()
    with pytest.raises(ValueError):
        ma.create_sound_from_pcm(a, tone(), 1, group=ma.create_sound_group(b))
    with pytest.raises(TypeError):
        ma.create_sound_from_pcm(a, tone(), 1, group=ma.create_sound_from_pcm(a, tone(), 1))


# lifetime ------------------------------------------------------------------------------------------

def test_destroy_engine_takes_sounds():
    e = engine()
    group = ma.create_sound_group(e)
    sound = ma.create_sound_from_pcm(e, tone(), 1, group=group)
    sound.start()
    e.destroy()
    assert not sound.alive and not group.alive
    assert repr(sound) == "Sound(destroyed)"
    with pytest.raises(RuntimeError, match="sound"):
        sound.start()
    with pytest.raises(RuntimeError):
        ma.create_sound_from_pcm(e, tone(), 1)
    sound.destroy()


def test_sound_keeps_engine():
    sound = ma.create_sound_from_pcm(engine(), tone(), 1, flags=FLAT)
    gc.collect()
    assert sound.engine.alive
    sound.start()
    assert mix(sound.engine, 4)[0] == pytest.approx(0.5)


def test_cycles_collect():
    for _ in range(50):
        e = engine(loader=lambda path: None)
        sound = ma.create_sound_from_pcm(e, tone(), 1)
        sound.data = e                                  # sound -> engine -> loader; sound.data -> engine
        del e, sound
    gc.collect()


# files ---------------------------------------------------------------------------------------------

def test_file(tmp_path):
    folder = tmp_path / "звук"                          # UTF-8 paths on every platform
    folder.mkdir()
    path = folder / "tone.wav"
    path.write_bytes(wav_bytes(4800))
    e = engine()
    sound = ma.create_sound(e, str(path), ma.SOUND_FLAG_DECODE | FLAT)
    assert sound.length_in_pcm_frames == 4800
    assert sound.data_format[1:] == (1, RATE)
    sound.start()
    assert mix(e, 10)[0] == pytest.approx(0.5, abs=1e-3)
    copy = ma.copy_sound(sound, FLAT)
    assert copy.length_in_pcm_frames == 4800 and copy.engine is e
    streamed = ma.create_sound(e, str(path), ma.SOUND_FLAG_STREAM)
    assert streamed.length_in_pcm_frames == 4800
    e.play_sound(str(path))
    with pytest.raises(ma.Error) as raised:
        ma.create_sound(e, str(folder / "missing.wav"))
    assert raised.value.code != 0


def test_loader():
    files = {"tone.wav": wav_bytes(2400), "short.wav": wav_bytes(100)}
    asked = []

    def loader(path):
        asked.append(path)
        if path == "boom.wav":
            raise KeyError(path)
        return files.get(path)

    e = engine(loader=loader)
    assert e.loader is loader
    sound = ma.create_sound(e, "tone.wav", FLAT)
    assert sound.length_in_pcm_frames == 2400 and "tone.wav" in asked
    sound.start()
    assert mix(e, 10)[0] == pytest.approx(0.5, abs=1e-3)
    with pytest.raises(ma.Error):
        ma.create_sound(e, "missing.wav")
    with pytest.raises(KeyError):
        ma.create_sound(e, "boom.wav")
    with pytest.raises(KeyError):
        e.play_sound("boom.wav")
    streamed = ma.create_sound(e, "tone.wav", ma.SOUND_FLAG_STREAM | FLAT)
    assert streamed.length_in_pcm_frames == 2400
    e.play_sound("short.wav")
    mix(e, 200)
    e.destroy()


def test_loader_async():
    e = engine(loader=lambda path: wav_bytes(1200))
    sound = ma.create_sound(e, "any.wav", ma.SOUND_FLAG_DECODE | ma.SOUND_FLAG_ASYNC | FLAT)
    assert sound.data_format[1:] == (1, RATE)           # waits for the load, GIL released
    sound.start()
    ended = ()
    for _ in range(1000):                               # decoding goes on in the background
        mix(e, 480)
        if ended := e.ended():
            break
        time.sleep(0.001)
    assert ended == (sound,)
    e.destroy()


# a real device -------------------------------------------------------------------------------------

def test_device():
    try:
        e = ma.create_engine(no_auto_start=True)
    except ma.Error as error:
        pytest.skip(f"no playback device: {error}")
    assert e.channels > 0 and e.sample_rate > 0
    e.start()
    sound = ma.create_sound_from_pcm(e, array.array("f", [0.0] * 480), 1)
    sound.start()
    e.stop()
    e.destroy()
    assert not sound.alive
