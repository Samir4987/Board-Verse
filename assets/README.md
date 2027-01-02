# BOARDVERSE Assets

This folder holds optional external game resources. The executable should continue to work when these files are absent, using its built-in fallback artwork/audio.

## Planned layout

- `audio/music/` — optional original background-music files.
- `audio/voice/` — short voice cues and character catchphrases, grouped by game/object.
- `ui/` — menu panels, buttons, icons, and interface decorations.
- `backgrounds/` — game-table and board backgrounds.

## Supported image formats

The current Windows image-import path recognizes PNG, JPEG, BMP, and GIF (first frame only). Prefer transparent PNG for sprites. Keep assets reasonably small for the 32-bit, low-memory target.

Only include artwork and audio that you created, have permission to use, or that is otherwise licensed for redistribution.
