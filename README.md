# The Cage — plugins

In-house audio plugins for The Cage (Bullpen Records). AU + VST3 for macOS, built with JUCE.

| Plugin | What it does | Docs |
|---|---|---|
| **Cage Reference** | A/B against a reference (Spotify via BlackHole or any track) with loudness match, LUFS/true peak/PLR, tonal-balance bars and spectrum overlay | [setup](docs/Reference-setup.md) |

![Cage Reference](docs/cage-reference-ui.png)

**Install:** see [docs/INSTALL.md](docs/INSTALL.md). Every push to `main` builds on GitHub Actions; download from the run's artifacts. Push a tag like `v0.1.0` to publish a Release zip.

## Layout

```
shared/            meters (BS.1770 loudness, true peak, correlation), spectrum, look & feel
plugins/<Name>/    one folder per plugin
tests/             meter accuracy tests (EBU Tech 3341 style)
```

Adding a plugin: copy `plugins/Reference` to `plugins/<Name>`, change the name, `BUNDLE_ID` and `PLUGIN_CODE` (4 unique characters) in its CMakeLists, and add `add_subdirectory(plugins/<Name>)` to the root CMakeLists.

## Building locally (Mac)

```
cmake -B build -G Xcode -DCAGE_COPY_AFTER_BUILD=ON
cmake --build build --config Release
```

## License note

JUCE 8 is dual-licensed (AGPLv3 or JUCE commercial/Starter licence). Fine for in-house use; check JUCE licensing before selling these.
