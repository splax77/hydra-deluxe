# Clone Hero 1.0 (build 4045): the encrypted .sng song and its checksum

Source: `encrypted_song.cs` beside this file: blocks copied unchanged from the `ilspycmd` 11.0.0.9375 single-file output
of 1.0's `Assembly-CSharp.dll` that `note_shuffle.md` names, made 2026-12-19 in session e6604113. Lines 1 to 4 are lines
41053 to 41056 (a song entry's constructor), lines 6 to 13 are lines 40613 to 40620 (opening an encrypted song), lines
15 to 35 are lines 11126 to 11146 (the container's constructor), lines 37 to 66 are lines 102718 to 102747 (its
metadata reader), lines 68 to 96 are lines 41084 to 41112 (the song entry taking that metadata) and lines 98 to 102 are
lines 40973 to 40977 (setting the checksum). Build 4045 has no addresses; the names here are our own.

## Plain version

In 1.0 a song file ending in `.sng` is the game's encrypted format. Its checksum, the one Note Shuffle seeds from
(NL-85), is not hashed from anything: it is the last 16 bytes of the song's metadata. The container must start with
version 20210228, whose four bytes are `4b4\x01`, and its metadata fields come in the same order as the files Hydra
reads as `.srb` (`srb_parse_metadata` in src/parse/srb.cpp). No 1.0 DLL holds the text `SNGPKG`.

## The lines

Line 4: a path ending in `.sng` that is not a folder is an encrypted song. Line 13: such a song is opened as the
encrypted container. Lines 31 to 34: the container reads a version number and goes on only when it is 20210228; line 34
reads the metadata. Lines 39 to 46: eight length-prefixed strings. Lines 47 to 58: twelve difficulty bytes. Lines 59 to
63: the preview start, the icon name, the playlist track, the album track and the song length. Lines 64 and 65: 16
bytes, the checksum. Line 95: the song entry passes those 16 bytes on, and lines 98 to 102 make them its checksum.

Whether any 1.0 player has a `.sng` song, and whether a 1.1 `.srb` file is byte for byte a 1.0 `.sng`, was not
checked: only the header and the metadata layout were compared.
