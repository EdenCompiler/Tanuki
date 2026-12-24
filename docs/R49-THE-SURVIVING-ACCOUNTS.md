# R49 — The surviving accounts

The original four witnesses and their quests, Redactor, Stone Garden, Moon Pool, the hidden closing ring and the eight-mouth finale remain intact. The nine other districts now tell their own human stories rather than merely providing scenery, magic deposits and a short request.

Each district has an authored inquiry with a named sponsor and a second local witness. Speak to the sponsor, interview the witness, collect a record from a physical location or recover a trusted copy through restoration/dungeon exploration, then return to decide how the record should be used. The decision changes actual settlement food, tools, reputation and local social accord (not merely dialogue text). The two speakers remember the result; the journal records the consequence and the closing credits include outcome-specific pages for completed inquiries.

| Region | Chapter | Physical evidence | Decision |
|---|---|---|---|
| Moonpetal Marches | An Orchard Between Two Homes | Read the old boundary stone | Shared orchard or compensated ownership |
| Amber Steppe | The Price of a Road | Clear two ink creatures at the confiscation ledger | Family restitution or shared crossing |
| Whitepine Crown | The Empty Winter Watch | Light the frost cairn lamp | Traveler shelter or transparent public watch |
| Lotus Fen | The Boats That Carried Names | Light the reed signal lamp | Anonymous public tally or private family accounts |
| Golden Basin | The Mill's Second Bell | Donate two rice balls and inspect canceled slips | Worker committee or equal public rations |
| Ironwood Reach | The Apprentice's Mark | Clear two guardians of the tool chest | Reopen the forge or independent trade contract |
| Jade Coast | The Boat Without a Name | Read the stranded ship's logbook | Protected berth or public harbor order |
| Sable Reach | The Census of Ash | Light the memorial lantern | Protect memorial or equal road access |
| Crownlands | The Last Petition | Read the hidden petition | Distributed copies or independent review |

Every inquiry supports a second way to obtain the evidence: interview the witness and restore the district's refuge, or recover its dungeon reliquary. These options do not fabricate another completed objective and do not consume the physical-site donation. All remaining decisions are still mandatory for the chapter; the old grimoire and both magical disciplines are unchanged.

## Main campaign structure

- Act I remains the opening and unrestricted exploration of the four original witnesses.
- Newly started R49 campaigns must also resolve the Jade Coast, Sable Reach and Crownlands inquiries before the Council can adopt its charter. The original four witness quests remain separately required. The other six inquiries are optional narrative chapters and can be completed during or after the main story.
- The Council explicitly hears the consequences of those three new witnesses before the existing charter vote. After the original Kakko ending, additional story pages describe the decisions the player actually made, not a fixed ending checklist.
- Existing saves remain compatible: old four-witness progress is not invalidated and the new chapters can be explored without a retroactive main-quest gate.

## Engineering and verification

Chapter flags are region-keyed portable save data. Physical evidence marks and foes spawn only in the active region, near their authored site. A small cached shared-mesh record marker is visible in both desktop and native Android scene generation; no new static terrain pack or mesh library is required. The normal quest journal, social conversation choices, spell compiler and world interaction path are reused rather than bypassed.

`tests/r49-campaign-extension.lisp` travels through all nine districts via the atlas, triggers live NPC conversations and choices, verifies physical evidence including real Light casts, damage to real foes, a real two-rice donation, a live R48 refuge alternate at Jade Coast, both alternative branches per inquiry, save roundtrip, seven-witness charter gating and runtime ending pages. The fixture grants the original four completed witness flags to focus on the new work. The separate `tests/r49-archive-route.lisp` verifies the original dungeon key, defeated guardians, opened seal, recovered reliquary and return provide evidence without taking two rice or giving refuge completion. Existing R42/R48 regressions cover the original campaign and ecological recovery. `tests/r49-campaign-render.lisp` captures the actual desktop GL dialogue, evidence marker, and decision menu; the Android-policy frame fixture separately verifies the native evidence batch.

The native APK is a preview build; real phone FPS/audio are not established by host tests.
