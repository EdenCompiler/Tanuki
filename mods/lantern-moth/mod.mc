mod lantern-moth {
 api = 8;
 author = "Dev"; license = "MIT"; version = "2.0";
 description = "A luminous visitor to the opening valley.";
 creature moth { species = moth-spirit; name = "Lantern Moth"; at = (-61, 0, -6); hostile = false; }
 creature moth-east { species = moth-spirit; name = "Lantern Moth"; at = (-51,0,-4); hostile = false; }
 spell hum-lamp { school = mandala; source = "inscribe Hum\n hum nearest-lantern"; }
 spell lure-moths { school = mandala; source = "inscribe Lure\n lure all-moths"; }

 subsystem stories {
   dialogue moth-whisper { actor = moth; name = "Lantern Moth"; text = "The brightest trail is rarely the straightest one."; }
 }

 subsystem world {
   object meadow-lamp-west { kind = lantern; at = (-59,0,-10); mass = 5; }
   object meadow-lamp-east { kind = lantern; at = (-52,0,-9); mass = 5; }
   object meadow-lamp-north { kind = lantern; at = (-56,0,-1); mass = 5; }
   object meadow-sprout-west { kind = sprout; at = (-58,0,-12); }
   object meadow-sprout-east { kind = sprout; at = (-51,0,-11); }
   object meadow-sprout-north { kind = sprout; at = (-55,0,1); }
   region moth-meadow {
     name = "Moth Meadow";
     description = "The moths remember where the light was.";
     center = (-56, 0, -6);
     radius = 12;
   }
   creature wick { species = tanuki; name = "Old Wick"; at = (-52, 0, -2); hostile = false; }
   offer lantern-oil {
     actor = wick;
     label = "Lantern Oil";
     description = "Refills your ink and adds one point to maximum ink.";
     price = 12; limit = 5;
     effect = max-ink 1;
   }
 }
 subsystem stories {
   dialogue wick-greeting {
     actor = wick; name = "Old Wick";
     text = "Oil, lantern oil! Refills a brush. Does not refill a wisp.";
   }
   story wisp-ring {
     title = "The Wisp Ring";
     page first {
       text = "The moths gather in a circle and fall silent. Something small and blue is burning in the grass.";
     }
     page second {
       text = "\"Lanterns,\" Cho whispers. \"Lost ones. They want somewhere to be.\"";
     }
   }
   conversation wick-conditional {
     title = "Old Wick"; actor = wick;
     page after {
       entry = true; when ("flag.cleared-wisp-ring", eq, 1);
       speaker = "Old Wick";
       text = "The wisps are home. Have some oil, on the house. (It is not on the house.)";
       next = end; shop = true;
     }
     page before {
       entry = true; speaker = "Old Wick";
       text = "Oil, lantern oil! Refills a brush. Does not refill a wisp.";
       next = end; shop = true;
     }
   }
   lore moth-diary {
     name = "A Moth's Diary";
     text = "Day 1: ate light. Day 2: ate more light. Day 3: the tanuki arrived and I wrote everything down. Day 4: I am a footnote now.";
     at = (-58, 0, -10);
   }
   quest moth-meadow-restored {
     name = "Moth Meadow";
     description = "Light the three lanterns, awaken their sprouts with HUM, and lure both moths to rest.";
     goal = sanctuary moth-meadow;
     coins = 0; xp = 2;
     requires-shrine = moon-pool;
     notice = "The moths remember the way home.";
   }
   quest moth-friend {
     name = "Friend of Moths";
     description = "Calm the Wisp Ring after discovering Moth Meadow.";
     goal = encounter wisp-ring;
     coins = 0; xp = 2;
   }
   encounter wisp-ring {
     name = "The Wisp Ring";
     at = (-56, 0, -24); radius = 9;
     requires-region = moth-meadow;
     requires-quest = moth-meadow-restored; intro = wisp-ring;
     wave = wisp, 3;
     wave = wisp, 4 + imp, 1;
     coins = 30; xp = 2;
   }
 }
}
