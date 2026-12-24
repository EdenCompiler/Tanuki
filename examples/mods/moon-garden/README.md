# Moon Garden (ModC 7)

An opt-in authored model example for the native ModC SDK. The beacon geometry, colors and animated glimmer match the original SDK example. Copy `mod.mc` to the game's mods directory (or use the package importer according to the main SDK guide).

## Native model extension

`rig` registers named, articulated parts. `mesh = "sphere"` selects a Leaf unit mesh. `surface = "stone"` selects a Leaf surface preset. Other fields are `at`, `rot` (radians), `scale`, `color`, `glow`, `glow_swing`, `bob`, `swing`, `frequency` (radians/sec) and `phase` (radians). Earlier parts can be named as `parent = stem`; child translations inherit parent rotation but not geometry scale, matching the original Leaf model DSL. Named meshes can be authored as bounded lathe profiles:

```c
mesh bowl { sides=24; caps=true; ring(.1,0); ring(.3,.2); ring(.32,.25); }
rig tea { part cup { mesh=custom bowl; surface="jade"; } }
placement table { rig=tea; at=(8,0,5); }
```

`placement` draws a rig at terrain-relative coordinates or on a named creature from the same mod (`actor=guide;`). Rotation/scale are optional. `translation pt-br "English text" = "Texto português";` supplies a locale override. `data` stores immutable named scalar/string/Boolean/vector records under the owning mod's namespace, fetched by the native extension query API. Records, profile rings, polygons and rig parts are bounded to keep mobile resource use predictable.
