# R48 — The living pigments

The campaign still uses ten fixed, separately streamed districts. All ten now have persistent restoration that changes the living world. Lantern Court remains the original tutorial recovery; the other nine authored refuges are optional local projects, not a second mandatory campaign or a collection of extra Grimoire programs.

| District | Refuge | Actual marks | Local benefit |
| --- | --- | --- | --- |
| Quoted Valley | Lantern refuge | Original three Court lamps | Spring, woodland, Ume and Margin Vault route |
| Moonpetal Marches | Rainpetal Orchard | Light, growth | Petalbrook orchard food, deer and songbirds |
| Amber Steppe | Copper Well | Two lights | Sunreed supplies, watering refuge, hares |
| Whitepine Crown | Hearth of Pine | Two lights | Whitepine woodcraft, deer and hare |
| Lotus Fen | Singing Reedbank | Light, growth | Lotus Landing food and fibers, songbirds |
| Golden Basin | First Furrow | Growth, light | Goldgrain irrigation and food, hares |
| Ironwood Reach | Emberroot Terrace | Two lights | Ironvale smithing supplies, deer and timber |
| Jade Coast | Sea-Glass Refuge | Two lights | Lotus Landing trade, sea glass and songbirds |
| Sable Reach | Nightwater Oasis | Two lights | Sunreed caravan supplies, hares and songbird |
| Crownlands | Common Orchard | Light, growth | Whitepine communal food and tools, deer |

Each remote project is visible in the journal after visiting its district. The third local resident mentions it during dialogue. Explore the marked refuge, cast ordinary permitted Light or Growth on the two physical targets, and watch the color return. Growth is still subject to existing mastery and story rules. Do not import additional built-in patterns.

Completing both marks unlocks a physical ink gate and a shortcut into that district's existing dungeon. The gate is blocked before completion, but does not block the original dungeon entrance or main story. A real finite-stock spring and forage site support three initial wild animals; wildlife uses the normal movement, needs, regrowth and breeding systems. Three new renewable resource nodes per refuge use the standard seasonal harvest cooldown. The linked settlement receives a single immediate food/tools/trust benefit and smaller ongoing daily yields even when the district is not loaded. Production is season-aware, bounded on return from long trips, and never credits ruined settlements.

Region status, anchor layout, target entities, wildlife identities, habitat stock, production stamp and harvested node cooldowns are saved. The atlas shows restored status. Regional habitats use stable, region-keyed state so home ecology and remote wildlife cannot be mixed by travel or dungeon entry. No remote terrain arrays are resident simultaneously. A cached shared-mesh gate kit is drawn only nearby; static valley bake is unchanged.

## Validation

`tests/r48-regional-restoration.lisp` drives actual compiler/VM casts in all nine remote districts, checks that one cast is insufficient, verifies restoration colors, physical collision opening, three wildlife and three materials per district, direct dungeon entry and return, persistent IDs and stock references across travel and serialization, no cross-dungeon habitat leakage, and bounded daily production without duplicate same-day credit. The test grants the learned Growth spell in its fixture rather than replaying the entire campaign to reach it. R47's opening recovery regression checks the original tutorial route independently.

Two actual low-end desktop GL captures of Rainpetal Orchard and Copper Well show the same camera before and after the real casts. The complete restored scenes submitted 68,693 and 64,457 triangles, respectively, in these particular captures (not device FPS measurements).

Mobile real-device frame rates and long-session behavior still require on-device testing. The existing four Grimoire examples per discipline are unchanged.
