#include "patterns.h"
typedef struct {School school; SpellPattern spell;} Lesson;
#define S(name,hint,code) {MANDALA,{name,hint,code}}
#define L(name,hint,code) {LOOM,{name,hint,code}}
/* Original world-script.lisp and small-school-patterns, expressed in the
   distinct native languages. Physical scales use native units (65% = .65). */
static const Lesson lessons[] = {
    S("First Sentence","Read a lantern; restore only a dark flame.",
      "inscribe FirstSentence\nwhen radiance of nearest-lantern equals 0\n  radiance of nearest-lantern becomes 1\nend"),
    S("Inspect Self","Read your hearts and ink without paying.",
      "inscribe InspectSelf\nask health of self\nask ink-level of self"),
    S("Moon Vector","One aimed impulse, not a guaranteed hit.",
      "inscribe MoonVector\nimpulse of self becomes 1"),
    S("Green Covenant","Restore only the sprouts missing life.",
      "inscribe GreenCovenant\nfor each all-sprouts\n  when growth of current equals 0\n    growth of current becomes 1\n  end\nend"),
    S("Measured Mend","Draft a bounded two-heart revision and commit.",
      "inscribe MeasuredMend\nremember n as health of self\nforesee mend for health of self as min(heart-limit of self, n + 2)\naffirm mend"),
    S("Read the Margin","Fire only if the opponent is unshielded.",
      "inscribe ReadMargin\nwhen guard-state of nearest-foe equals 0\n  impulse of self becomes 1\nend"),
    S("Guarded Revision","Pierce two hearts only while a foe is shielded.",
      "inscribe GuardedRevision\nwhen guard-state of nearest-foe equals 1\n  health of nearest-foe becomes max(0, health of nearest-foe - 2)\nend"),
    S("Steam Clause","Ignite soaked ink; otherwise prepare water.",
      "inscribe SteamClause\nwhen wetness of nearest-foe equals 1\n  heat of nearest-foe becomes 1\notherwise\n  wetness of nearest-foe becomes 1\nend"),
    S("Frost Interpreter","Choose fracture, freeze or wetness by state.",
      "inscribe FrostInterpreter\nwhen frost-state of nearest-foe equals 1\n  fracture of nearest-foe becomes 1\notherwise\n  when wetness of nearest-foe equals 1\n    frost-state of nearest-foe becomes 1\n  otherwise\n    wetness of nearest-foe becomes 1\n  end\nend"),
    S("Witness Counter","Observe the historical pigments.",
      "inscribe WitnessCounter\nsay pigments of self"),
    S("Lighter Gravity","Reduce gravity by thirty percent of normal.",
      "inscribe LighterGravity\ngravity-percent of self falls by 30"),
    S("Featherfall","Reduce gravity to 65 percent.",
      "inscribe Featherfall\ngravity-percent of self becomes 65"),
    S("Stone Stance","Set your inertial mass to 160 percent of baseline.",
      "inscribe StoneStance\nmass-percent of self becomes 160"),
    S("Ice Skates","Reduce traction to 30 percent.",
      "inscribe IceSkates\nfriction-percent of self becomes 30"),
    S("Kinetic Step","Channel forward momentum.",
      "inscribe KineticStep\nradial-momentum of self becomes 8"),
    S("Pushback","Rewrite an enemy's outward momentum.",
      "inscribe Pushback\nradial-momentum of nearest-foe becomes 8"),
    S("Draw Near","Pull an ordinary foe toward you.",
      "inscribe DrawNear\nradial-momentum of nearest-foe becomes -8"),
    S("Read the Sky","Read pressure, humidity, shear and vorticity.",
      "inscribe ReadSky\nsay air-pressure of air\nsay humidity-percent of air\nsay air-shear of air\nsay vorticity of air"),
    S("Borrowed Storm","Edit existing moist air instead of conjuring a vortex.",
      "inscribe BorrowedStorm\nwhen vortex-active of air equals 0 and ambient-humidity-percent of air + 20 at-least 55\n  when humidity-percent of air below 55\n    humidity-percent of air becomes min(95, ambient-humidity-percent of air + 20)\n  end\n  air-pressure of air becomes max(980, round(ambient-pressure of air) - 20)\n  air-shear of air becomes min(20, round(ambient-shear of air) + 8)\notherwise\n  say vorticity of air\nend"),
    S("Arcane Vortex","Create an expensive storm without weather prerequisites.",
      "inscribe ArcaneVortex\nsummon vortex"),
    S("Water Patch","Place a water dose in the ground.",
      "inscribe WaterPatch\nspread water"),
    S("Cold Patch","Freeze nearby deposited water.",
      "inscribe ColdPatch\nspread cold"),
    S("Fire Patch","Place a flame dose on nearby ground.",
      "inscribe FirePatch\nspread fire"),
    S("Fire Dart","Aim a shallow fire dose at a foe or moving air.",
      "inscribe FireDart\nsend fire with 1 across 12"),
    S("Water Dart","Quench heat or soak a target.",
      "inscribe WaterDart\nsend water with 1 across 12"),
    S("Cold Dart","Freeze wet matter.",
      "inscribe ColdDart\nsend cold with 1 across 12"),
    S("Charge Dart","Conduct through wet matter and wind.",
      "inscribe ChargeDart\nsend charge with 1 across 12"),
    S("Lift Matter","Lift a nearby loose object.",
      "inscribe LiftMatter\nlift-momentum of nearest-object becomes 6"),
    S("Rolling Stone","Launch an existing object.",
      "inscribe RollingStone\nradial-momentum of nearest-object becomes 8"),
    S("Arcane Boulder","Create and launch a temporary boulder.",
      "inscribe ArcaneBoulder\nsummon boulder"),
    S("Monsoon","Soak a target and four nearest foes within 4.5 paces. 6 ink.",
      "inscribe Monsoon\nmonsoon of nearest-foe becomes 1"),
    S("Tempest","Master reaction: strike through soaked foes. 8 ink.",
      "inscribe Tempest\ntempest of nearest-wet becomes 1"),
    L("Wind Needle","Aim a thin moving natural volume.",
      "warp 1 1 2\nthread wind\nflow jet 1\nhold 1\nslide 8\nbind"),
    L("Breathing Room","A stationary outward volume.",
      "warp 0 2 2\nflow repel 1\nbind"),
    L("Rising Debris","Height-limited natural updraft.",
      "warp 2 2 3\nflow updraft 2\nhold 2\nbind"),
    L("Spinning Threads","A rotating field that can be dyed.",
      "warp 2 2 3\nflow orbit 2\nhold 2\nbind"),
    L("Ink Beam","Strong pure-ink moving beam.",
      "warp 2 3 3\nthread ink\nform beam\nflow jet 3\nhold 2\nslide 12\nbind"),
    L("Dye Flame","Add a paid fire dose to a field.","dye ink fire"),
    L("Release","End the nearest woven field.","cut"),
    L("Water Patch","Dye the current volume with available water.","dye wind water"),
    L("Ink Flame","Supply flame with ink rather than existing matter.",
      "warp 1 1 2\nflow orbit 1\nhold 2\nbind\ndye ink fire"),
    L("Guided Current","Launch a stationary woven volume.","cast-off 8 0"),
    L("Turn Thread","Turn the nearest active field.","turn 90"),
    L("Rose of Repulsion","A powerful outward pure-ink ring.",
      "warp 0 4 5\nthread ink\nform ring\nflow repel 5\nhold 3\nbind"),
    L("Borrowed Attraction","Gather bodies using existing wind.",
      "warp 3 3 2\nflow attract 2\nhold 2\nbind"),
    L("Spiral Flame","Rotate wind, then feed in a finite fire dose.",
      "warp 3 3 3\nflow orbit 3\nhold 4\nbind\ndye ink fire")
};
#undef S
#undef L
int spell_catalogue_count(void){return 14+(int)(sizeof lessons/sizeof *lessons);}
SpellPattern spell_catalogue(int index,School *school){
    static const char *const names[]={"Borrowed whirlwind","Arcane fire tornado","Moving field","Feed fire","Shift field","Cut field"};
    static const char *const hints[]={"Borrow local wind and bind it into an orbit.","Manifest a stronger field from Ink and feed it fire.","Send a moving jet of natural wind.","Mix fire into an existing wind field.","Move the nearest woven field.","Release the nearest woven field."};
    if(index<0||index>=spell_catalogue_count())return (SpellPattern){0};
    if(index<6){*school=MANDALA;return *spell_pattern(index);}
    if(index<12){*school=LOOM;return (SpellPattern){names[index-6],hints[index-6],spell_recipe(LOOM,index-6)};}
    if(index==12){*school=MANDALA;return (SpellPattern){"Creek Bolt","Draw physical water only when a source is nearby.","inscribe CreekBolt\nwhen water-near of self equals 1\n  draw water with 2 across 12\nend"};}
    if(index==13){*school=LOOM;return (SpellPattern){"River Weave","Borrow water overlapping natural wind.","warp 1 2 2\nthread wind\nform disc\nflow orbit 2\nhold 3\nbind\ndye wind water"};}
    const Lesson *lesson=&lessons[index-14];*school=lesson->school;return lesson->spell;
}
