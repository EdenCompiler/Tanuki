# Original Tanuki reference restoration

Based on the user-supplied December 18, 2026 archive `tanuki(3).zip`. The original README, lore, shrine and spell source, rendering shader, and the included first-area screenshots were inspected directly.

## Original canon retained

The Moon Scribe wrote the Hollow as a sentence, closing it with a ring. When that ring disappeared, the eight-mouthed Yamata-no-Kakko escaped the unfinished bracket. Ink crossed the land: lanterns went dark, trees forgot spring and the colors disappeared. Poko carries a scroll, a gourd and a belly drum; Cho is the moth who lives in the margins. Bunbuku was entrusted with the closing ring and swallowed it for safekeeping. Drumming the teapot frees the ring. The eight mouths must then be worn down and sealed. Ume remembers spring, and blooming individual withered trees is a meaningful local act earning praise.

The current authored covenant storyline frames the same causal myth and keeps the original twist, the Moon Pool, and the eight-mouth finale. The Redactor is a separate servant of an unjust command, not the source of the missing ring or a replacement for Yamata-no-Kakko. The newer faction choices, people and two schools supplement the original, rather than erase it.

## Restore spatial pigment, not just saturation

The original renderer defined a growing circular restoration zone (ragged edges and gold-colored moving front), with a violet ink wash, hatching and blots. BLOOM restores 5–7 paces around a plant; shrine completion restores its larger reach. The new campaign starts with **zero restored zones**; player actions supply them. There is no gratuitous starter patch. Desktop and mobile use the same original world-space boundary, violet wash, gold front and biome pigments. The mobile variant uses the existing noise sample for hatching and no additional terrain texture reads.

Roads, houses and static scenery now participate too, through cached immutable instance buffers: only the corruption channel changes, not triangles, animation transforms or geometry. The color progression is saved per region. Quest districts restore fully once resolved; released dungeon relics add a unique local color zone at the entrance after exit. Creative mode retains its explicit toggle; normal adventures must earn recovery.

The original code used the Lisp-style glyph syntax in this snapshot; R43 keeps the existing current magical language and systems rather than reverting the entire engine.

## Verification
Actual Mesa desktop headless rendering (opening 144,890 submitted triangles, restored area the same count) reproduced the violet ink wash and colored buildings/roads after recovery. OpenGL ES 3.2 Mesa compiled the actual phone shaders and renderer without errors. The original-lore fixture passed start-with-zero-zones, original Moon Scribe and Yamata story, and one-time dungeon relic recovery/exit/re-entry. Actual user phone FPS and visual/audio behavior remain unverified.
