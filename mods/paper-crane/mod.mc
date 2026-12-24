mod paper-crane {
 api = 5;
 author = "Dev"; license = "MIT"; version = "2.0";
 description = "Tsuru, the Paper Crane, visits the Moon Dojo.";
 requires = "core";
 creature tsuru { species = crane; name = "Tsuru"; at = (9, 0, 13); hostile = false; }

 subsystem stories {
   dialogue tsuru-lesson { actor = tsuru; name = "Tsuru"; text = "Feel where the air wants to go, then draw your mark."; }
 }
}
