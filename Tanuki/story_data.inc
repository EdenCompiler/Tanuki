/* Authored Colors of the Covenant. Coordinates and waves follow the Lisp campaign. */
static const PilgrimageStage pilgrimage_stages[] = {
    { .title = "The world without ink", .speaker = "Cho", .x = 0.0f, .z = 5.1f,
      .action = PILGRIM_TALK, .pigment = 0, .lines = {
          "Look at the meadow, Poko. The ink did not merely darken it. Someone scraped the pigments out of the Moon Scribe's first sentence.",
          "The old bells carried four colors between human and animal villages. If we find their memories, we can paint the valley again. The first light is at the Lantern Court.",
          "Reality is a program. Every lantern has a RADIANCE field. Press 1 to run Lantern Seal: radiance of nearest-lantern becomes 1. Press E to inspect the actual source. Aim and press 3 to send a moving warp. The separate Margin language anchors space, shapes force, and commits a woven field.",
          "There are two schools. The Covenant Scribes may read and edit existing clauses. The Margin Weavers compose new fields, which the Covenant forbade after the Blankstorm. Even borrowing wind is forbidden if you weave a field. Practice away from witnesses; help villagers to regain their trust.",
          "Scribes draw circular mandalas. Margin Weavers tie a lattice of ink threads, the Loom of the Margin. A woven knot is an instruction, and the thread carries the force.",
      }, },
    { .title = "Wake the Lantern Court", .speaker = "", .x = -30.0f, .z = 18.0f,
      .action = PILGRIM_LIGHT, .pigment = 0, .lines = {
          "Three little flames. Gold is the promise that a traveler will find a road home. READ inspects a clause; REWRITE changes only lawful fields. Margin Weavers use the separate flat thread script; weave shape and force in a spatial grid. The closing parenthesis makes a whole sentence.",
          "On the western trail the ink has gathered into creatures. They are not the villagers who mistrust one another; they are the things that feed on that mistrust.",
      }, },
    { .title = "Clear the west crossing", .speaker = "", .x = -73.0f, .z = -22.0f,
      .action = PILGRIM_BATTLE, .pigment = 0, .lines = {
          "These blots were tearing the lantern thread. Bunbuku's receipt tells us that someone has been collecting old promises.",
          "The Moss Archive stands beyond the crossing. Its walls are older than either village. Even the stone remembers what the king ordered erased.",
      }, .waves = {
          {{IMP}, {2}},
          {{SHELL, SPITTER}, {1, 1}},
      }, },
    { .title = "Read the archivist's stone", .speaker = "Old Bunbuku", .x = -112.0f, .z = -69.0f,
      .action = PILGRIM_TALK, .pigment = 1, .lines = {
          "A human mason made the first bell's frame and an animal scribe inscribed it. Neither could finish the work alone. Their names have been scratched from the stone. The margin holds a forbidden field diagram; the licensed Scribes tried to erase it.",
          "The king commissioned a Redactor after a granary fire. It was meant to remove dangerous spells from old records. Fear taught it to erase people instead.",
          "The western groves have lost the green of living things. Restore the sprouts and see if the old covenant responds.",
      }, },
    { .title = "Bring green to the grove", .speaker = "", .x = -187.0f, .z = -90.0f,
      .action = PILGRIM_BLOOM, .pigment = 1, .lines = {
          "Green is a living promise, not a command. Use the Growth Seal: growth of nearest-sprout becomes 1. With loops, conditions and reads you can awaken the grove without touching plants already awake.",
          "Petalbrook's lanternmakers taught this glyph to all travelers before mistrust split the villages. Follow the next road into the orchard.",
      }, },
    { .title = "Defend the orchard road", .speaker = "", .x = -235.0f, .z = -94.0f,
      .action = PILGRIM_BATTLE, .pigment = 1, .lines = {
          "The Briar Maw was a flower that forgot it could open without biting. The orchard is remembering spring.",
          "The lanternmakers' old witness is at Petalbrook's square. Show them that a living glyph can heal as well as harm.",
      }, .waves = {
          {{BRIAR_MAW, IMP}, {1, 2}},
          {{LANTERN_MOTH, SHELL}, {1, 1}},
          {{PAPER_MANTIS, BRIAR_MAW}, {1, 1}},
      }, },
    { .title = "Petalbrook's green promise", .speaker = "Momo", .x = -296.0f, .z = -91.0f,
      .action = PILGRIM_TALK, .pigment = 1, .lines = {
          "Momo's lantern guild kept this stone when the king's soldiers took the records. Its carving shows a blossom and a human hand sharing the same brush.",
          "The animals still remember the axes, traps and burned homes. They will not forgive simply because somebody says they should. They want to see the people who harmed them make a different choice.",
          "Our next witness watched the snowy road to Whitepine. Take the repaired lantern north, and return the colors that made the road recognizable.",
      }, },
    { .title = "Relight the blossom gate", .speaker = "", .x = -355.0f, .z = 5.0f,
      .action = PILGRIM_LIGHT, .pigment = 0, .lines = {
          "The orchard petals are pink again. Their light is a signal: a courier who sees it knows that somebody will be waiting at the next hearth.",
          "Past the gate the road curves north. The erased marks have learned to mimic the wardens that once protected these caravans.",
      }, },
    { .title = "Protect the northwood", .speaker = "", .x = -337.0f, .z = 100.0f,
      .action = PILGRIM_BATTLE, .pigment = 1, .lines = {
          "A guard is supposed to protect a home, not decide who deserves one. The gatekeepers forgot that distinction when the Redactor stole their colors.",
          "Look for the pale cairns on the snowy approach. They mark the place where a lanternmaker last saw a human astronomer.",
      }, .waves = {
          {{SHELL, PAPER_MANTIS}, {1, 2}},
          {{DASH, LANTERN_MOTH}, {1, 2}},
          {{ARCHIVE_WARDEN}, {1}},
      }, },
    { .title = "Light the northern cairns", .speaker = "", .x = -273.0f, .z = 186.0f,
      .action = PILGRIM_LIGHT, .pigment = 2, .lines = {
          "Whitepine's people count the moon by watching glass prisms on these stones. Without color, they can no longer tell the seasons apart.",
          "Each restored cairn reflects a different shade. The astronomers' notes say that even a difference of color can teach a truth that a single color cannot.",
      }, },
    { .title = "Hear the watchkeeper", .speaker = "Keeper Elias", .x = -213.0f, .z = 247.0f,
      .action = PILGRIM_TALK, .pigment = 2, .lines = {
          "The watchkeeper left a letter here when travelers stopped coming. His family suffered in the granary fire, and he was told that all animal magic was responsible.",
          "Yet the last person to save his daughter was a fox with healing ink. He wrote that name in his ledger. The Redactor tried to cut it out.",
          "The frost road still carries the astronomers' memory. Bring its light back before the guardian mistakes you for a word it must erase.",
      }, },
    { .title = "Free the frost guardian", .speaker = "", .x = -153.0f, .z = 315.0f,
      .action = PILGRIM_BATTLE, .pigment = 2, .lines = {
          "The Hollow Astronomer counts the stars because the king commanded it to watch for forbidden magic. Now it can count the same stars that belonged to both peoples.",
          "The white light holds every color together. Whitepine will remember that no one owns the moon.",
      }, .waves = {
          {{GLASS_WISP, PAPER_MANTIS}, {2, 1}},
          {{ASTRONOMER, COMMA}, {1, 1}},
      }, },
    { .title = "Whitepine's shared moon", .speaker = "Astronomer Asa", .x = -76.0f, .z = 313.0f,
      .action = PILGRIM_TALK, .pigment = 2, .lines = {
          "The astronomers' stone carries two signatures. One human, one owl. They learned DRAFT makes a revision without changing reality; COMMIT checks that the original value has not changed.",
          "Whitepine's keeper has agreed to reopen the winter road. It is a small act, not a sudden cure for an old fear. The colors give people something they can see changing.",
          "The Amber Steppe's wind has buried the next witness. Our route turns east through the high country and down to Sunreed.",
      }, },
    { .title = "Wake the ridge herbs", .speaker = "", .x = 16.0f, .z = 378.0f,
      .action = PILGRIM_BLOOM, .pigment = 1, .lines = {
          "Even among snow and rock, little herbs hold a green that the Redactor could never understand. The ridge's color is returning.",
          "The next valley is colored by the sun, not the moon. But these are still the same roads, leading to the same people.",
      }, },
    { .title = "Break the ridge blockade", .speaker = "", .x = 109.0f, .z = 324.0f,
      .action = PILGRIM_BATTLE, .pigment = 2, .lines = {
          "The Redactor's servants cannot cross a truthful sentence. They try to block every road carrying a witness to another village.",
          "We have opened the pass. On the steppe, gold belongs to both the grain the humans grow and the lanterns the animals make.",
      }, .waves = {
          {{DASH, GLASS_WISP}, {1, 2}},
          {{DAGGER, SHELL}, {1, 1}},
          {{RED_SENTINEL}, {1}},
      }, },
    { .title = "Restore the sun markers", .speaker = "", .x = 187.0f, .z = 235.0f,
      .action = PILGRIM_LIGHT, .pigment = 0, .lines = {
          "The travelers painted the sandstone markers in the color of ripe grain. Each marker used to point toward a water trough or a safe place to sleep.",
          "The first agreement was not about who could use ink. It was a promise that a stranger would never be left thirsty.",
      }, },
    { .title = "Drive ink from the dunes", .speaker = "", .x = 268.0f, .z = 205.0f,
      .action = PILGRIM_BATTLE, .pigment = 3, .lines = {
          "The Red Sentinel was made from the fear that every stranger is dangerous. Its charges could have broken the gate into Sunreed.",
          "The caravan captain can see the restored stones from the road. Perhaps she will believe the witness now.",
      }, .waves = {
          {{DASH, SPITTER}, {1, 2}},
          {{PAPER_MANTIS, RED_SENTINEL}, {1, 1}},
      }, },
    { .title = "Sunreed's amber promise", .speaker = "Surveyor Neri", .x = 304.0f, .z = 95.0f,
      .action = PILGRIM_TALK, .pigment = 3, .lines = {
          "Sunreed's keeper remembers the lost granary. No one should ask him to pretend it did not happen. But blaming every animal has cost his village years of medicine, music and trade.",
          "The recovered stone bears the seal of his own ancestor, alongside the lanternmaker's. The Redactor rubbed away the second name and left only the fear.",
          "The keeper promises to share the restored colors with Petalbrook. The final records were carried into Lotus Fen. We will follow the old southern trade road.",
      }, },
    { .title = "Revive the oasis", .speaker = "", .x = 344.0f, .z = -5.0f,
      .action = PILGRIM_BLOOM, .pigment = 1, .lines = {
          "Water and green life are what make a road possible in the steppe. The oasis belonged to no king and no guild.",
          "The lotus gatherers kept the last pages. They hid them here and then fled to the water, where the Redactor's servants could not follow.",
      }, },
    { .title = "Clear the southern canyon", .speaker = "", .x = 329.0f, .z = -113.0f,
      .action = PILGRIM_BATTLE, .pigment = 3, .lines = {
          "These servants have no names of their own. They are fragments of orders that have been repeated so often that they forgot who gave them.",
          "The way south is open. Look for the blue lantern's reflection on the marsh; it leads to Lotus Landing.",
      }, .waves = {
          {{BRIAR_MAW, PAPER_MANTIS}, {1, 2}},
          {{GLASS_WISP, SPITTER}, {2, 1}},
          {{ARCHIVE_WARDEN, IMP}, {1, 1}},
      }, },
    { .title = "Light the marsh causeway", .speaker = "", .x = 276.0f, .z = -214.0f,
      .action = PILGRIM_LIGHT, .pigment = 4, .lines = {
          "Blue is the color of a memory that survives the rain. The causeway carried both fishers and farmers, and the lanterns kept their feet on dry ground.",
          "The people of Lotus Landing guarded the old records because the Redactor could not tell water from ink. Follow their lanterns.",
      }, },
    { .title = "Lotus Landing's blue promise", .speaker = "Boatkeeper Suzu", .x = 175.0f, .z = -298.0f,
      .action = PILGRIM_TALK, .pigment = 4, .lines = {
          "The lotus keeper saved the pages by folding them into little boats. A human child and an otter child sailed them through the dark, away from the soldiers.",
          "Their parents called them foolish. The books they saved are the only reason we know that the four villages had once shared a covenant.",
          "The last page names the Redactor. It mistook a command for permission to erase any name. You can READ the four PIGMENTS, never overwrite them. History is not a mutable variable.",
      }, },
    { .title = "Defend the reed crossing", .speaker = "", .x = 100.0f, .z = -350.0f,
      .action = PILGRIM_BATTLE, .pigment = 4, .lines = {
          "The marsh guardians were supposed to protect the little boats. The Redactor has twisted their vigil into an attack on anything that carries a name.",
          "We have freed the crossing. The four pigments are ready, but the final bell will need a living witness to ring it.",
      }, .waves = {
          {{LANTERN_MOTH, GLASS_WISP}, {2, 2}},
          {{BRIAR_MAW, PAPER_MANTIS}, {1, 2}},
          {{RED_SENTINEL}, {1}},
      }, },
    { .title = "Revive the willow path", .speaker = "", .x = 21.0f, .z = -264.0f,
      .action = PILGRIM_BLOOM, .pigment = 4, .lines = {
          "The willow's leaves hang like unfinished words. A living sentence can bend without breaking; the Redactor cannot understand why.",
          "Cho has found a last inscription among the roots. It says we do not need to erase the painful parts of history to write something better.",
      }, },
    { .title = "Light the returning road", .speaker = "", .x = -58.0f, .z = -171.0f,
      .action = PILGRIM_LIGHT, .pigment = 0, .lines = {
          "The returning road is full of colors that once seemed impossible to mix. A traveler can see the restored regions from here.",
          "The final guardians guard the hill below the Hollow. We will open the way for the witnesses to meet again.",
      }, },
    { .title = "Open the road to the Hollow", .speaker = "", .x = -60.0f, .z = -70.0f,
      .action = PILGRIM_BATTLE, .pigment = 0, .lines = {
          "The last wardens are free. They were written to preserve a covenant, not to destroy its witnesses.",
          "Poko, the Redactor is not the Moon Scribe. It is a servant that was given an impossible order. We can stop it without becoming another author of fear.",
      }, .waves = {
          {{PAPER_MANTIS, SHELL}, {2, 1}},
          {{GLASS_WISP, DAGGER}, {2, 1}},
          {{ARCHIVE_WARDEN}, {1}},
          {{RED_SENTINEL}, {1}},
      }, },
    { .title = "Remember the four pigments", .speaker = "Cho", .x = 4.0f, .z = -21.0f,
      .action = PILGRIM_TALK, .pigment = 0, .lines = {
          "Gold for a road home. Green for a living spring. White for the shared moon. Blue for the memory that survives. The four pigments belong together.",
          "We learned the truth not by guessing who was guilty, but by listening. The bell can carry every name, even the names the Redactor cut out.",
          "Bell Court lies beyond the lake. Follow the lakeside trail, and prepare your spells before confronting the guardian.",
      }, },
    { .title = "Confront the Redactor", .speaker = "", .x = 23.0f, .z = 43.0f,
      .action = PILGRIM_BATTLE, .pigment = 5, .lines = {
          "The Redactor's mask breaks. Beneath it is not a monster's face, but an empty page on which someone wrote a terrible command.",
          "No one should be erased for being human or animal. The guardian has fallen, and the last color is free. Take it to the bell.",
      }, .waves = {
          {{PAPER_MANTIS, LANTERN_MOTH}, {2, 2}},
          {{GLASS_WISP, SHELL}, {2, 2}},
          {{REDACTOR}, {1}},
      }, },
    { .title = "Ring the restored covenant", .speaker = "Cho", .x = 23.0f, .z = 47.0f,
      .action = PILGRIM_TALK, .pigment = 0, .lines = {
          "Poko rings the bell, and the colors answer. Four distant villages look up together. In the sky the Moon Scribe's sentence is still unfinished, but the valley no longer looks forgotten.",
          "The covenant does not promise that people will never quarrel. It promises that nobody will be written out of the world merely for belonging to the other people.",
          "Cho lands gently on Poko's scroll. One chapter is complete. The closing parenthesis still waits somewhere beyond the horizon.",
      }, },
};

/* The Handborn branch changes the intro, west ambush, archival puzzle and
   reunion; all other stages use the common route. */
static const PilgrimageStage serpent_awake = {
    .title = "The reed-born exile", .speaker = "Cho", .x = 0, .z = 5.1f,
    .action = PILGRIM_TALK, .pigment = 0, .lines = {
        "Poko, you are a serpent from the reed settlements, driven out after the Covenant branded your family's weaving illegal.",
        "Cho found you curled beside the Hollow's moonstone. Prove that the ink can restore instead of erase. Your claw strikes and coil pulse can break ink creatures.",
        "Reality is a program. Every lantern has a RADIANCE field. Press 1 to run Lantern Seal: radiance of nearest-lantern becomes 1. Press E to inspect the actual source. Aim and press 3 to send a moving warp. The separate Margin language anchors space, shapes force, and commits a woven field.",
        "There are two schools. The Covenant Scribes may read and edit existing clauses. The Margin Weavers compose new fields, which the Covenant forbade after the Blankstorm. Even borrowing wind is forbidden if you weave a field. Practice away from witnesses; help villagers to regain their trust.",
        "Scribes draw circular mandalas. Margin Weavers tie a lattice of ink threads, the Loom of the Margin. A woven knot is an instruction, and the thread carries the force."
    }
};
static const PilgrimageStage serpent_crossing = {
    .title = "The serpent's ambush", .speaker = "", .x = -73, .z = -22,
    .action = PILGRIM_BATTLE, .pigment = 0,
    .lines = {
        "The Redactor's scouts recognized the serpent mark and guarded the west crossing. Your trail is watched more closely than a Hollow native's.",
        "You survived the ambush. The exile's witness lantern waits in the Moss Archive."
    }, .waves = {{{IMP, LANTERN_MOTH}, {1, 1}}, {{SHELL, DASH}, {1, 1}}}
};
static const PilgrimageStage serpent_archive = {
    .title = "Restore the exiled weaver's lanterns", .speaker = "",
    .x = -112, .z = -69, .action = PILGRIM_LIGHT, .pigment = 1, .lines = {
        "Your family's names were removed from the archive, and a forbidden diagram was sealed beside the record.",
        "These three lanterns light the erased names. The Covenant cannot claim a person's identity as an error. Now the grove waits."
    }
};
static const PilgrimageStage serpent_lotus = {
    .title = "Return to the reed homeland", .speaker = "Boatkeeper Suzu",
    .x = 175, .z = -298, .action = PILGRIM_TALK, .pigment = 4, .lines = {
        "The reed elders recognize the serpent who was sent away. They hid the family's ink loom to keep the wardens from burning it.",
        "You return with witnesses from both cultures. The elders agree that neither school should own the truth.",
        "The last page names the Redactor. You can READ the four PIGMENTS, never overwrite them."
    }
};

/* The original shorter demo: named witnesses, a real missing page, and a
   parenthesis that cannot be killed until the player closes its gaping head. */
static const PilgrimageStage accord_stages[] = {
    {.title="Meet Bunbuku",.speaker="Bunbuku",.x=5,.z=3,.action=PILGRIM_TALK,.lines={
        "Poko! There was a light on the trade road last night. This morning it has vanished, and the valley's lanterns have forgotten how to burn.",
        "The humans blame animal magic. Petalbrook blames the humans. Someone is writing that quarrel into the world.",
        "First, bring back the light. I drew a recipe in your spellbook: press F1 to read it, or 1 to cast it. You need all three lanterns alight.",
        "I'll find the truth. A sentence is better with both sides in it."}},
    {.title="Relight the Lantern Court",.speaker="",.x=-30,.z=18,.action=PILGRIM_LIGHT,.lines={
        "The three lanterns wake. A golden thread briefly runs between them, pointing west towards Petalbrook.",
        "Cho reads the thread: 'The old trade lantern can be found if we listen to both villages.' Petalbrook's waystone answers your brush. Press M to travel."}},
    {.title="Find Petalbrook's lost tale",.speaker="",.x=-310,.z=-100,.action=PILGRIM_COLLECT,.lines={
        "The torn page carries two signatures: a blossom and a sun. Neither village wrote this promise alone.","Take the tale to Momo, the lanternmakers' keeper."}},
    {.title="Hear the lanternmakers",.speaker="Momo",.x=-310.6223f,.z=-99.1128f,.action=PILGRIM_TALK,.lines={
        "You found our lost tale! Blossoms guide the travelers; each year we lend Sunreed a lantern so their caravans find the pass.",
        "Our courier saw something with a mouth like an unfinished ring. But Sunreed thinks we stole the light. Take this tale to Azri.",
        "The tale also teaches RIME. DRENCH a foe, then RIME freezes it. SHATTER breaks the ice. Look in your Glyphs journal.",
        "The old story says humans and animals once kept the road together. Sunreed has offered a waystone; open your map with M."}},
    {.title="Speak with Sunreed's keeper",.speaker="Azri",.x=320.5995f,.z=104.1162f,.action=PILGRIM_TALK,.pigment=3,.lines={
        "An animal with a spellbook. My grandmother lost a granary to magic. Please, don't open your brush in the streets.",
        "The lanternmakers lent you their light. Their courier saw an unfinished ring take it.",
        "Then prove it. Something prowls the trade road past the southern gate. Defend the road, away from our houses.",
        "I found a closing glyph on the old page. Wear the creature down until it gapes, then cast SEAL with 3. STRIKE is on 2. Keep some ink for the last word.",
        "Use MONSOON on the raiders, then SURGE to conduct through them. I marked two empty pages of your book."}},
    {.title="Defeat the Loose Parenthesis",.speaker="",.x=211.1893f,.z=65.9966f,.action=PILGRIM_BATTLE,.pigment=5,.lines={
        "The mouth closes with a gentle click. Black ink drips upwards, becoming sparks. A small lantern drops into Poko's paws.",
        "It bears two signatures: a blossom and a sun. Take it back to Sunreed. Neither village wrote this monster."},.waves={{{IMP},{2}},{{OPEN_PARENTHESIS},{1}}}},
    {.title="Return the trade lantern",.speaker="Azri",.x=320.5995f,.z=104.1162f,.action=PILGRIM_TALK,.pigment=3,.lines={
        "Our lantern! And the soot on it is ink, not the smoke of a fire. Petalbrook was telling the truth.",
        "Please light the road together again. I don't think either village should walk in the dark.",
        "Agreed. I'll send a caravan of grain and a letter of apology. You have a home at our hearth, little magician.",
        "One small line healed. But what wrote the creature into the road? The Moon is still missing its closing parenthesis."}}
};
static const PilgrimageStage source_accord_shop={.title="Bunbuku",.speaker="Bunbuku",.x=5,.z=3,.lines={
    "The Court will guide you. Follow the gold mark, young one.","If you need supplies, I can spare some tea and rice."}};
static const PilgrimageStage source_accord_find_tale={.title="Momo",.speaker="Momo",.x=-310.6223f,.z=-99.1128f,.lines={
    "Our courier lost a tale in the square. Find the glowing page; it explains why the lantern matters."}};
static const PilgrimageStage source_accord_wait={.title="Azri",.speaker="Azri",.x=320.5995f,.z=104.1162f,.lines={
    "The gate leads to the trade road. Bring back the light when the ring is silent."}};
static const PilgrimageStage source_accord_ending={.title="The Lantern Accord",.speaker="",.lines={
    "At dusk, Sunreed's caravans hang Petalbrook's lantern at the gate. For the first time in years, both peoples share its light.",
    "The road opens. Poko looks back and sees the ink turn into a tiny closing parenthesis. Cho whispers: 'One chapter has an ending. The whole valley is still waiting.'",
    "Far above the clouds, eight voices answer the missing Moon Scribe. The next page is unwritten. Thank you for playing Tanuki and the Quoted Moon."}};
static const PilgrimageStage source_accord_boss_intro={.title="The Loose Parenthesis",.speaker="",.lines={
    "The stolen lantern hangs in a knot of black ink. A creature falls from the blot, then the road closes around you.",
    "Cho: 'A fragment of Yamata-no-Kakko! First silence the raiders. When its mouth gapes, use SEAL. Don't let it finish its question.'"}};

static const PilgrimageStage witness_stages[] = {
    { .title = "Hear the broken bell", .speaker = "Bell Echo", .x = 0, .z = 5.1f,
      .action = PILGRIM_TALK, .lines = {
        "The Moon Scribe wrote the valley, but a second hand helped. Someone erased her name.",
        "The bell remembers. Follow the standing stones. I'll lend you some ink and four combat spells.",
        "No one deserves to be an unfinished sentence."
    }},
    { .title = "Read the Stone of Names", .speaker = "Stone of Names", .x = 8, .z = 13,
      .action = PILGRIM_TALK, .lines = {
        "Before the trade roads, a human mason and an animal scribe built this bell together.",
        "An ink creature is trying to scrub the names away. Don't let it reach the next stone."
    }},
    { .title = "Survive the ink ambush", .speaker = "", .x = 16, .z = 30,
      .action = PILGRIM_BATTLE, .pigment = 5,
      .lines = {"The erasers have fallen. Their ink runs toward the broken covenant."},
      .waves = {{{IMP},{2}},{{SHELL},{1}}}},
    { .title = "Read the broken covenant", .speaker = "Bell Echo", .x = 18, .z = 35,
      .action = PILGRIM_TALK, .lines = {
        "The Redactor was created to remove dangerous words. A frightened king ordered it to erase every mention of the shared covenant.",
        "It can no longer tell memory from danger. In the Bell Court, bring it down before it erases the witness entirely."
    }},
    { .title = "Defeat the Redactor", .speaker = "", .x = 23, .z = 43,
      .action = PILGRIM_BATTLE, .pigment = 5,
      .lines = {"The Redactor's mask cracks. A woman's voice rings freely from the bell for the first time in centuries."},
      .waves = {{{PAPER_MANTIS,LANTERN_MOTH},{1,1}},{{REDACTOR},{1}}}},
    { .title = "Choose what the bell remembers", .speaker = "Bell Echo", .x = 23, .z = 47,
      .action = PILGRIM_TALK, .lines = {
        "I was the second hand. My name disappeared, and only its echo remained.",
        "Will you give our names back to the bell, or lay my echo to rest and keep the true account yourself?"
    }}
};
static const PilgrimageStage witness_remember = {
    .title = "A Covenant Remembered", .speaker = "Bell Echo", .x = 23, .z = 47,
    .action = PILGRIM_TALK, .lines = {
        "Poko restores the names to the bell. A promise made by human and animal hands rings across the valley.",
        "The Moon can write a world, but only those who live in it can decide what is worth remembering."
    }
};
static const PilgrimageStage witness_rest = {
    .title = "A Witness at Rest", .speaker = "Bell Echo", .x = 23, .z = 47,
    .action = PILGRIM_TALK, .lines = {
        "The bell falls silent. Poko keeps the true account, so no one can erase those names again.",
        "Cho folds the last page into a small paper lantern. The witness is free to rest."
    }
};

/* These are separate story cards in the original, after the final witness conversation. */
static const PilgrimageStage source_pilgrimage_ending={.title="A World of Color",.speaker="",.x=23,.z=47,.lines={
    "The four bells answer. The valley shines in colors that no king, guardian or scribe can own.",
    "The closing parenthesis remains missing. Poko's journey is only beginning, but now the road is open for everyone.",
    "Chapter I is complete. The valley remains open. The missing parenthesis awaits beyond the covenant."
}};
static const char *const source_rank_lines[]={NULL,NULL,
    "Apprentice: GROWTH (2), a REPEL field (4) and MENDING (5). Five ink. Learn to move, launch and feed fields.",
    "Scribe: learn RING and BEAM shapes and PURE-INK sources. Manifesting energy costs much more than borrowing the valley’s wind.",
    "Moonwright: combine material, shape and force. Fire reacts with water, cold with water, charge with wet ink. Seven ink.",
    "Covenant: strongest pure-ink fields and complex functions. The four villages grant knowledge, not permission to erase people."
};
