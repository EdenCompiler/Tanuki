# R58 — A Name for the Traveler

The authored campaign still uses the tanuki protagonist. Choosing New Game, difficulty and Tanuki now opens a dedicated name page. Keep Poko (the selected default), type a new name, or tap the same on-screen keyboard on phone or desktop. The keyboard includes accented Portuguese glyphs, uppercase/lowercase, spaces, punctuation, erase and reset. Press Enter or Begin journey to continue; Back returns without changing the save.

Names support up to 24 characters of the game's Latin/Portuguese font repertoire. At least one supported letter is required, and leading/repeated/trailing spaces normalize before use. Control characters and unsupported glyphs are rejected. Naming is new-game-only, avoiding accidental renaming of another slot during replay.

The chosen name is a separate world flag, serialized by the existing UTF-8 save codec. No change to avatar race, gameplay identifiers, quest requirements, spell source, or the canonical English/Portuguese story catalog. Authored dialogue and story presentation substitute the player's chosen name after localization; speaker labels, HUD, character record, journal heading, and save detail include the chosen name. Earlier saves without the flag retain Poko. Serpent remains a separately named Extras challenge actor, not a selectable campaign species.

The name page is a UI-only frame, with matching pointer hit boxes and no world scene geometry. The regression in `tests/r58-character-naming.lisp` exercises the actual Game-step keyboard and Android pointer transform at 1612×720 and 960×540, both languages, accent editing, validation, real save files, legacy defaults, and campaign/Extras restrictions.
