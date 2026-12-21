mod salt-flats {
 api = 6;
 author = "Dev"; license = "MIT"; version = "2.0";
 description = "Salt crystal decorations and a charged seal.";
 spell salt-spark { school = mandala; source = "inscribe Spark\n send charge with 2 across 18"; }
 model crystal { tube (18, 0, 18) (0.7, 1.8, 0.03) (0.72, 0.86, 0.91); }

 subsystem world {
   object salt-tree { kind = withered; at = (0,0,-184); movable = false; mass = 20; }
   region salt-flats {
     name = "The Salt Flats";
     description = "A white pan where nothing grows but small, stubborn things, and the sky is very large.";
     center = (0, 0, -168);
     radius = 44;
   }
 }
 subsystem stories {
   quest salt-walk {
     name = "Walk the Salt Flats";
     description = "Find the forgotten salt pan south of the Hollow.";
     goal = region salt-flats;
     coins = 0; xp = 2;
   }
   lore salt-note {
     name = "Salt";
     text = "The Scribe spilled a whole jar of ink here and tried to wipe it up with sand. It dried as salt. Everything he ever crossed out is in this white.";
     at = (6, 0, -160);
   }
   lore salt-star {
     name = "A Small Hope";
     text = "One blue flower grows in the middle of the pan. It does not know it is impossible.";
     at = (-14, 0, -178);
   }
 }
}
