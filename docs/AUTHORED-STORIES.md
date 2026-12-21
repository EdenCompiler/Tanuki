# Authored stories on PC

New Game remains open-ended. The broken bell at the Stone Circle starts
**The Bell That Remembers** in a running world; it does not replace the save
or change prepared spells. Extras also lets players launch it independently.
Follow the two inscriptions, defeat the encounters, then choose whether the
bell keeps the names or the witness rests. The choices leave different records
and grant different rewards.

**The Colors of the Covenant** is the 29-objective pilgrimage. The Tanuki and
Handborn Serpent share the route but have different early dialogue, a different
western ambush, and a separate archive objective for the Serpent. Follow the
painted trail markers, light or grow actual world objects with two prepared
Covenant Seals, and clear each wave before reading the next memory. Completed
stops restore color around the site; the village witnesses restore wider areas.
The ending restores color everywhere.

**The Lantern Accord** is the shorter seven-objective route. Meet Bunbuku,
restore the Lantern Court, find the lost page and bring it to Momo, then speak
with Azri. Interact again at each invitation point to use its waystone, or make
the trip on foot. Wear down the Loose Parenthesis and use the prepared Closing
Seal while its mouth gapes. Return the lantern to Azri.

Tanuki/story.c contains the shared state machine and Tanuki/story_data.inc
contains the authored routes. No story step is marked complete by a timer.
The story test covers both pilgrimage origins and bell endings, plus the
Lantern Accord, using native casts, encounters, and save/load.
