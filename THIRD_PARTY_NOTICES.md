# Third-party notices

This file is a release checklist as well as a notice index. The release archive must contain the license text or a durable source/license reference for each dependency actually shipped in that artifact.

| Component or asset | Where used | Notice to retain |
| --- | --- | --- |
| Qt | Qt GUI, network, multimedia, and deployed runtime | Follow the Qt LGPL/GPL/commercial terms for the selected Qt build and include the applicable notice. |
| Qt Frameless Window DarkStyle / DarkStyleModern | `platform/qt/DarkStyleModern.h` and QSS | MIT notice and original copyright attribution. |
| maddy | Update changelog Markdown rendering | MIT notice and original copyright attribution. |
| AVIR | Single-frame image resizing | MIT notice and original copyright attribution. |
| QRecentFilesMenu | Recent-file menu | MIT notice and original copyright attribution. |
| Recursive bilateral filtering | Processing filter implementation | Preserve the upstream MIT notices for each included implementation. |
| LMMSE demosaicing | `src/librtprocess` integration | Preserve the upstream BSD notice and copyright attribution. |
| Sobel filter | Processing filter implementation | Preserve the upstream Apache License 2.0 notice. |
| Double-J Design icons | UI icon assets | Preserve the CC BY 4.0 attribution and link. |
| OpenJPH | JPEG 2000 support | Include the license and notices from the exact vendored OpenJPH source shipped. |
| FFmpeg | Export helper binary | Include the exact FFmpeg build's license/configuration notices and source offer where required. |
| raw2mlv | Transcode helper binary | Include the exact helper's upstream license and source/redistribution terms. |

The in-app About dialog contains historical attribution links. Keep those credits synchronized with this file when dependencies or bundled assets change. Do not mark a component's license as verified solely from this index; confirm it against the exact source and binary included in the release.
