# native/emit/ -- functions the engine's link aliases point at

The reconstruction's link (`src/engine/*/link/aliases.rsp`) points names at
functions that Visual C++ kept as out-of-line copies: template members and
inline functions. Clang emits such a function only where something uses it
under its own name, and here nothing does, so these files make it emit them:

- `engine_emit.cpp`: templates and inline functions from headers
  (`CPacket::ReadType`/`WriteType`, `BaseDelete<uint8>`), and two empty
  callbacks Visual C++ folded onto an empty destructor.
- `<source>.cpp`: a translation unit compiled in place of the engine source
  of that name, which includes it and then instantiates what needs a type
  defined only in that file.
- `dmusic.cpp`: not for the aliases: DirectMusic's objects, over the
  platform layer's music player (`plat/nolfplat_music.cpp`).

`native/tools/mklink.py` lists anything still left over in
`out/native/link/engine/report.txt`.
