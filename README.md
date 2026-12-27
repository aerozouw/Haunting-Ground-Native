# Haunting Ground on Android

An experimental ARM64 Android version of [OpenHuey](https://github.com/ArnautDaniel/OpenHuey), a
rewrite of Haunting Ground (PS2, 2005). It is native code: no PS2 emulator inside.

**No game data is included.** You need a disc image (`.iso`) made from your own disc, USA or
European. The app reads it on your phone. Please don't ask for one here.

> [!WARNING]
> **Download this app only from this GitHub page.** Do not download it from piracy websites. Their
> copies may have viruses hidden inside.

## Install

1. Copy your own `.iso` to the phone, for example into Download.
2. Download the APK from the [latest release](https://github.com/aerozouw/Haunting-Ground-Native/releases/latest)
   and install it.
3. Open the app, tap **Allow** so it can read your files, then **Start**.

It needs Android 9 or newer, a 64-bit ARM phone and OpenGL ES 3.2.

## State

This is a personal experiment, not a finished product.

| GPU | State |
|---|---|
| Mali-G720 (Poco X8 Pro) | Played on this phone at about 60 fps, up to 0.14. |
| Adreno (Snapdragon) | Prepared since 0.11, **not tested on a real phone yet**. |

What this port adds to OpenHuey:

- an OpenGL ES 3.2 path, with workarounds for rooms that vanished on Mali
- touch controls whose icons follow what you can do, and a button to skip cutscenes
- movies, 60 fps, automatic checkpoints
- an optional third-person camera over Fiona's shoulder (see below)
- a start page and graphics settings: resolution, FXAA or SSAA, anisotropic filtering, sharpening

### Third-person camera

It is off by default. Switch at any time with the camera button at the top left, or in **Settings >
Camera**, and drag on the right side of the screen to look around. Cutscenes keep the original
camera.

The rooms were made for fixed cameras, so this view fills in what they lack: a full sky outdoors,
and black doorways while a door is open. Some rooms may still show gaps. The way the sky is drawn is
new in 0.15 and was only tried in a test room, not yet in the game itself.

### Hewie

The paw button is yours to command him with: tap to call him, or hold for half a second (a sitting
dog appears) and let go to make him stay. Push it up to send him ahead, right to praise, left to
scold. In a new game he was missing from the cutscenes and ignored every command until a save was
loaded; 0.16 fixes that, so far tried only with a stand-in model in a test room.

If something looks wrong, open **Settings > Save to Download** and attach that log to an issue.
Have a look through it first: it names the folder your disc image is in.

## Build

On Linux, with the Android SDK (platform 36, build-tools 36.0.0), NDK r30, a JDK, CMake, Ninja and
Python 3, and the sources of SDL 3.4 and FFmpeg 7.1:

```
export ANDROID_HOME=... NDK=... SDL_SRC=... FFMPEG_SRC=...
sh openhuey-src/android/build-ffmpeg.sh ffmpeg-android
export FFMPEG=$PWD/ffmpeg-android
sh openhuey-src/android/build-apk.sh out
```

The script makes a signing key of its own the first time. An APK you build can't be installed over
the one here, because their keys differ.

## What is in here

- `openhuey-src/`: OpenHuey's engine and scripts with the Android changes. The first commit is
  OpenHuey as it was (commit `ee9ec5c`), then there is one commit for each version of this port.
- `openhuey-src/external/clankforth/`: ClankForth, its Forth, with one Android fix. Its TLS test
  key is left out.
- `apk/`: the app. `licenses/`: licences of what is built into it.

OpenHuey's decompilation of the original program isn't here. It is in OpenHuey's own repository,
and some of OpenHuey's documents in `openhuey-src/` refer to it.

## Licence

GPL-3.0 ([LICENSE](LICENSE)), as OpenHuey and ClankForth. The APK also has SDL 3 (zlib licence),
FFmpeg's MPEG-2 decoder (LGPL 2.1 or later, built by `build-ffmpeg.sh` from FFmpeg 7.1.1 without
changes) and a shader from Snapdragon Game Super Resolution (BSD-3-Clause).

The GitHub mark in the app only links to this page; it belongs to GitHub.

Haunting Ground is a game by Capcom. This project is not connected with Capcom or Sony.

## Contributors

| Who | What |
|---|---|
| [aerozouw](https://github.com/aerozouw) | Project owner: direction and all testing on the phone |
| [Claude](https://claude.com/claude-code) (Anthropic) | Android port code, written with Claude Code |
| Fadhillah Pasha | Lent a laptop for this project |
| Annisa | Lent a laptop for this project |

## Credits

- [ArnautDaniel](https://github.com/ArnautDaniel) and everyone who works on
  [OpenHuey](https://github.com/ArnautDaniel/OpenHuey) and
  [ClankForth](https://github.com/ArnautDaniel/ClankForth): this port stands on their work.
- The SDL and FFmpeg projects.

**Special thanks to my friends Fadhillah Pasha and Annisa, who lent me their laptops for this
project.**
