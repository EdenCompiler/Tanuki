object garden-lantern {
 kind = lantern; at = (8,0,8); movable = false; mass = 5; radiance = 0;
}
model garden-beacon {
 tube (8,0,8) (0.4,1.1,0.3) (0.38,0.24,0.20);
 leaf (8,1.4,8) (0.3,0.15,0.45) (0.45,0.7,0.56);
}
lore garden-letter {
 name = "A gardener's letter";
 text = "Leave the world a little brighter than you found it.";
 at = (8,0,8);
}
event visit-garden {
 name = "Moon Garden";
 description = "Visit the gardener's beacon.";
 goal = visit(8,0,8);
 coins = 3; xp = 2; trust = 0,1;
 notice = "The gardener thanks you.";
}
