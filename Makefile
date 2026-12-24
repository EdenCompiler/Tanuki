CC ?= cc
CFLAGS ?= -std=c11 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Wno-misleading-indentation -Wno-missing-field-initializers
CPPFLAGS += -I.
SDL_LIBS ?= -l:libSDL2-2.0.so.0
LDLIBS += -lm
BUILD = build
CORE = Leaf/mesh_pack.c Leaf/native_kernel.c Leaf/native_kernels.c Leaf/fixed_step.c Leaf/mesh_bank.c Leaf/lighting.c Leaf/math.c Leaf/model.c Leaf/particles.c Leaf/shader.c Leaf/vfx.c Leaf/physics.c Leaf/audio.c Leaf/score_io.c Leaf/animation.c Leaf/motion.c Leaf/texture.c Leaf/surface.c Leaf/reference_paint.c Leaf/atelier.c Leaf/geometry.c Leaf/architecture.c Leaf/path.c Tanuki/workshop.c Tanuki/journal.c Tanuki/terrain.c Tanuki/reference_terrain.c Tanuki/reference_scenery.c Tanuki/world.c Tanuki/magic.c Tanuki/source_vfx.c Tanuki/mandala.c Tanuki/mod_api.c Tanuki/mod_events.c Tanuki/mod_world.c Tanuki/mod_content_ext.c Tanuki/mod_spell_ext.c Tanuki/mod_combat_ext.c Tanuki/mod_story_ext.c Tanuki/mod_lessons.c Tanuki/mod_material_ext.c Tanuki/matter_props.c Tanuki/roads.c Tanuki/city.c Tanuki/life.c Tanuki/resident_mind.c Tanuki/foe_ai.c Tanuki/tactics.c Tanuki/chronicle.c Tanuki/land_use.c Tanuki/caravans.c Tanuki/hydrology.c Tanuki/water_magic.c Tanuki/kinetics.c Tanuki/economy.c Tanuki/refugees.c Tanuki/resources.c Tanuki/room_doors.c Tanuki/room_contents.c Tanuki/woodland.c Tanuki/scenery_layout.c Tanuki/hud_state.c Tanuki/quad_anatomy.c Tanuki/models.c Tanuki/model_architecture.c Tanuki/hero_models.c Tanuki/gear.c Tanuki/community.c Tanuki/military.c Tanuki/model_military.c Tanuki/conquest.c Tanuki/objects.c Tanuki/elemental.c Tanuki/patterns.c Tanuki/photo.c Tanuki/soundscape.c Tanuki/railway.c Tanuki/rivals.c Tanuki/bestiary.c Tanuki/dungeons.c Tanuki/intro.c Tanuki/landmarks.c Tanuki/deeds.c Tanuki/localization.c Tanuki/settings.c Tanuki/editor.c Tanuki/creative.c Tanuki/training.c Tanuki/story.c Tanuki/camera.c Tanuki/climate.c Tanuki/ecology.c Tanuki/encounters.c Leaf/topology.c Leaf/deform.c Leaf/spatial.c Leaf/solid.c Leaf/foundry.c Leaf/organic.c Leaf/painting.c Leaf/forge.c Leaf/showcase.c Leaf/grammar.c Leaf/indexed.c Leaf/profile.c Leaf/catalogue.c Leaf/sculpt.c Leaf/shapes.c Leaf/precision.c Leaf/fxgeo.c Leaf/volume_fx.c Leaf/scatter.c Leaf/frame_plan.c Leaf/scene_batch.c Tanuki/sculpts.c Tanuki/projectile_trace.c Tanuki/combat.c Tanuki/poses.c Tanuki/actor_pose.c
GAME = $(CORE) Tanuki/mod_material_render.c Leaf-gl/renderer.c Leaf-gl/png.c Tanuki/app.c
SRC = $(GAME) Leaf-gl/desktop.c
OBJECTS = $(SRC:%.c=$(BUILD)/%.o)
.PHONY: all test playtest clean
all: $(BUILD)/tanuki
$(BUILD)/tanuki: $(OBJECTS)
	$(CC) $(OBJECTS) $(SDL_LIBS) $(LDLIBS) -o $@
$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@
-include $(OBJECTS:.o=.d)
CORE_OBJECTS = $(CORE:%.c=$(BUILD)/%.o)
PC_TESTS = mobile_touch_test mobile_budget_test mesh_reuse_test mesh_pack_test native_kernel_test r39_world_start_test r39_founders_test r39_civic_turns_test r39_factions_test r39_research_test r39_history_test r39_city_projects_test r39_roads_test r39_lives_test r39_citizens_test r39_intelligence_test r39_wildlife_motion_test r39_navigation_test r39_rooms_test r39_city_lots_test r39_construction_test r39_discovery_test r39_shrines_test r39_merchants_test r39_ruins_test r39_gear_test r39_ledger_test r39_travel_test r39_mastery_test r39_combat_test r39_rewards_test r39_beast_phases_test r39_foe_life_test r39_story_test r39_accord_dialogue_test r39_intro_test r39_architecture_test r39_wild_art_test r39_beast_art_test r39_vfx_test source_hero_rigs_test r39_paint_test r39_redactor_art_test r39_interiors_ruins_test r39_volume_geometry_test r39_postfx_test mod_events_test r39_mod_world_test mod_content_ext_test mod_spell_ext_test mod_portable_test mod_lessons_test r39_mod_story_test mod_material_test mod_combat_ext_test r39_kindred_test r39_school_law_test r39_story_differences_test r39_quest_presentation_test r39_railway_test native_advanced_test r39_difficulty_test r39_physical_laws_test r39_numeric_functions_test r39_programmable_loom_test r39_vm_restarts_test r39_precise_physics_test r39_integrated_physics_test r39_civic_damage_test r39_boss_replay_test r39_living_replay_test r39_dormant_wildlife_test r39_entity_registry_test r39_room_travel_test r39_dynamic_roads_test r39_long_city_economy_test r39_city_research_test r39_city_capacity_test r39_city_layout_replay_test r39_long_military_test r39_military_impact_test r39_military_models_test r39_military_live_test conquest_test r38_world_oracle_test r38_reference_test climate_test magic_parity r9_audio_wardrobe r9_deeds r9_leaf scenery_test trials world_parity_test landmark_mod_test r9_intro dungeons editor_test training story_test camera_test mod_sdk creative_test
PC_TESTS += polity_test animation-sampling score_io_test settings_test bestiary_rigs_test workshop_test resident_rigs_test spell_particles surface_test atelier_test
PC_TESTS += lighting_test rival_art_test rival_moves_test source_strike_test shell_test aura_test status_combat_test glyph_progression_test weave_parity_test vortex_parity_test weave_art_test photo_test soundscape_test patterns_test elemental_test tactics_test projectile_trace_test resources_test railway_test refugees_test market_supply_test economy_test kinetics_test water_magic_test hydrology_test caravans_test land_use_test chronicle_test foe_ai_test resident_mind_test life_test city_growth_test civic_roads_test element_matter_test matter_props_test room_doors_test room_contents_test frame_plan_test woodland_test quad_anatomy_test scene_batch_test volume_fx_test actor_pose_test motion_runtime_test combat_test precision_test shader_vfx_test mandala_language_test serpent_ground_test solid_graph_test foundry_test organic_test painting_test forge_test showcase_test grammar_test indexed_test shapes_test sculpts_test
PC_TEST_BINS = $(PC_TESTS:%=$(BUILD)/test-%)
$(BUILD)/libleaf-tanuki.a: $(CORE_OBJECTS)
	$(AR) rcs $@ $^
$(BUILD)/tests: tests/test.c Leaf-mobile/touch.c $(BUILD)/libleaf-tanuki.a
	@mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(LDLIBS) -o $@
$(BUILD)/test-r9_leaf: tests/r9_leaf.c $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) -DR9_LEAF_STANDALONE $^ $(LDLIBS) -o $@
$(BUILD)/test-dungeons: tests/dungeons.c $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) -DR9_DUNGEONS_STANDALONE $^ $(LDLIBS) -o $@
$(BUILD)/test-%: tests/%.c $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(LDLIBS) -o $@
$(BUILD)/test-r39_world_start_test: tests/r39_world_start_test.c tests/fixtures/r39_world_start.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_founders_test: tests/r39_founders_test.c tests/fixtures/r39_founders.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_civic_turns_test: tests/r39_civic_turns_test.c tests/fixtures/r39_civic_turns.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_factions_test: tests/r39_factions_test.c tests/fixtures/r39_factions.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_research_test: tests/r39_research_test.c tests/fixtures/r39_research.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_history_test: tests/r39_history_test.c tests/fixtures/r39_history.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_city_projects_test: tests/r39_city_projects_test.c tests/fixtures/r39_city_projects.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_roads_test: tests/r39_roads_test.c tests/fixtures/r39_roads.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

test: $(BUILD)/tests $(PC_TEST_BINS)
	./$(BUILD)/tests
	@set -e; for t in $(PC_TEST_BINS); do echo "=== $$t ==="; if [ "$$t" = "$(BUILD)/test-trials" ]; then "$$t" "$(BUILD)/trial-record-test.dat"; else "$$t"; fi; done
playtest: $(BUILD)/tanuki
	SDL_VIDEODRIVER=offscreen ./$(BUILD)/tanuki --hidden --playtest --capture $(BUILD)/playtest.ppm
clean:
	rm -rf $(BUILD)

# Native code-generated compositions can be exported to standard audio formats.
.PHONY: score-export
score-export: $(BUILD)/leaf-score-export
$(BUILD)/leaf-score-export: examples/export_score.c $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(LDLIBS) -o $@

# Opt-in visual regressions use a real SDL/OpenGL context. On Linux run with
# SDL_VIDEODRIVER=offscreen when no display is attached.
.PHONY: test-visual
test-visual: $(BUILD)/test-mod-material-gl $(BUILD)/test-mod-api8-ui $(BUILD)/test-lighting-gl $(BUILD)/test-rival-lineup-gl $(BUILD)/test-shader-pipeline-gl $(BUILD)/test-grimoire-ui $(BUILD)/test-render-smoke $(BUILD)/test-atlas-tree-ui $(BUILD)/test-hud-ui $(BUILD)/test-conquest-ui $(BUILD)/test-story-presentation-ui
	./$(BUILD)/test-mod-material-gl
	./$(BUILD)/test-mod-api8-ui
	./$(BUILD)/test-lighting-gl
	./$(BUILD)/test-rival-lineup-gl
	./$(BUILD)/test-rival-lineup-gl $(BUILD)/ink-lineup.png ink
	./$(BUILD)/test-rival-lineup-gl $(BUILD)/margin-lineup.png margin
	./$(BUILD)/test-rival-lineup-gl $(BUILD)/kakko-lineup.png kakko
	./$(BUILD)/test-shader-pipeline-gl
	./$(BUILD)/test-grimoire-ui
	./$(BUILD)/test-render-smoke
	./$(BUILD)/test-atlas-tree-ui
	./$(BUILD)/test-hud-ui
	./$(BUILD)/test-conquest-ui
	./$(BUILD)/test-story-presentation-ui
$(BUILD)/test-grimoire-ui: tests/grimoire_ui.c $(GAME:%.c=$(BUILD)/%.o)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(SDL_LIBS) $(LDLIBS) -o $@
$(BUILD)/test-render-smoke: tests/render-smoke.c $(BUILD)/Leaf-gl/renderer.o $(BUILD)/Leaf-gl/png.o $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(SDL_LIBS) $(LDLIBS) -o $@
$(BUILD)/test-atlas-tree-ui: tests/atlas_tree_ui.c $(GAME:%.c=$(BUILD)/%.o)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(SDL_LIBS) $(LDLIBS) -o $@

$(BUILD)/test-story-presentation-ui: tests/story_presentation_ui.c $(GAME:%.c=$(BUILD)/%.o)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(SDL_LIBS) $(LDLIBS) -o $@

$(BUILD)/test-conquest-ui: tests/conquest_ui.c $(GAME:%.c=$(BUILD)/%.o)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(SDL_LIBS) $(LDLIBS) -o $@

$(BUILD)/test-hud-ui: tests/hud_ui.c $(GAME:%.c=$(BUILD)/%.o)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(SDL_LIBS) $(LDLIBS) -o $@

.PHONY: model-export
model-export: $(BUILD)/leaf-model-export
$(BUILD)/leaf-model-export: examples/export_models.c $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(LDLIBS) -o $@

.PHONY: unit-export
unit-export: $(BUILD)/leaf-unit-export
$(BUILD)/leaf-unit-export: examples/export_units.c $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(LDLIBS) -o $@

.PHONY: sculpt-export
sculpt-export: $(BUILD)/tanuki-sculpt-export
$(BUILD)/tanuki-sculpt-export: examples/export_sculpts.c $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(LDLIBS) -o $@

.PHONY: ui-parity-capture
ui-parity-capture: $(BUILD)/ui-parity-capture
$(BUILD)/ui-parity-capture: tests/ui_parity_capture.c $(GAME:%.c=$(BUILD)/%.o)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(SDL_LIBS) $(LDLIBS) -o $@

$(BUILD)/test-shader-pipeline-gl: tests/shader_pipeline_gl.c $(BUILD)/Leaf-gl/renderer.o $(BUILD)/Leaf-gl/png.o $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(SDL_LIBS) $(LDLIBS) -o $@

$(BUILD)/test-rival-lineup-gl: tests/rival_lineup_gl.c $(BUILD)/Leaf-gl/renderer.o $(BUILD)/Leaf-gl/png.o $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(SDL_LIBS) $(LDLIBS) -o $@

$(BUILD)/test-lighting-gl: tests/lighting_gl.c $(BUILD)/Leaf-gl/renderer.o $(BUILD)/Leaf-gl/png.o $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(SDL_LIBS) $(LDLIBS) -o $@

.PHONY: pack-meshes
pack-meshes: $(BUILD)/leaf-pack
$(BUILD)/leaf-pack: examples/pack_meshes.c $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(LDLIBS) -o $@

.PHONY: native-kernels
native-kernels: $(BUILD)/leaf-kernelc
	./$(BUILD)/leaf-kernelc Leaf/stock-kernels.leafk Leaf/native_kernels.c
$(BUILD)/leaf-kernelc: examples/compile_kernels.c Leaf/native_kernel.c
	@mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(LDLIBS) -o $@

.PHONY: native-objects
native-objects: $(BUILD)/leaf-kernelc $(BUILD)/leaf-objectc
	./$(BUILD)/leaf-kernelc Leaf/stock-kernels.leafk $(BUILD)/leaf-kernels.ll
	./$(BUILD)/leaf-objectc $(BUILD)/leaf-kernels.ll $(BUILD)/leaf-kernels-x86_64.o x86_64
	./$(BUILD)/leaf-objectc $(BUILD)/leaf-kernels.ll $(BUILD)/leaf-kernels-arm64.o arm64
$(BUILD)/leaf-objectc: examples/compile_object.c
	@mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< -ldl -o $@

$(BUILD)/tanuki-native: $(filter-out $(BUILD)/Leaf/native_kernels.o,$(OBJECTS)) $(BUILD)/leaf-kernels-x86_64.o
	$(CC) $^ $(SDL_LIBS) $(LDLIBS) -o $@
$(BUILD)/leaf-kernels-x86_64.o: $(BUILD)/leaf-kernelc $(BUILD)/leaf-objectc Leaf/stock-kernels.leafk
	./$(BUILD)/leaf-kernelc Leaf/stock-kernels.leafk $(BUILD)/leaf-kernels.ll
	./$(BUILD)/leaf-objectc $(BUILD)/leaf-kernels.ll $@ x86_64

$(BUILD)/test-r39_lives_test: tests/r39_lives_test.c tests/fixtures/r39_lives.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_long_military_test: tests/r39_long_military_test.c tests/fixtures/r39_long_military.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_military_impact_test: tests/r39_military_impact_test.c tests/fixtures/r39_military_impacts.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_military_live_test: tests/r39_military_live_test.c tests/fixtures/r39_military_live.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_room_travel_test: tests/r39_room_travel_test.c tests/fixtures/r39_room_travel.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_dynamic_roads_test: tests/r39_dynamic_roads_test.c tests/fixtures/r39_dynamic_roads.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_long_city_economy_test: tests/r39_long_city_economy_test.c tests/fixtures/r39_long_city_economy.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_city_research_test: tests/r39_city_research_test.c tests/fixtures/r39_history_yards.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_city_layout_replay_test: tests/r39_city_layout_replay_test.c tests/fixtures/r39_city_layout_replay.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_entity_registry_test: tests/r39_entity_registry_test.c tests/fixtures/r39_entity_registry.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_living_replay_test: tests/r39_living_replay_test.c tests/fixtures/r39_living_replay.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_citizens_test: tests/r39_citizens_test.c tests/fixtures/r39_citizens.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_intelligence_test: tests/r39_intelligence_test.c tests/fixtures/r39_intelligence.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_wildlife_motion_test: tests/r39_wildlife_motion_test.c tests/fixtures/r39_wildlife_motion.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_navigation_test: tests/r39_navigation_test.c tests/fixtures/r39_navigation.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_rooms_test: tests/r39_rooms_test.c tests/fixtures/r39_rooms.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-mobile_touch_test: tests/mobile_touch_test.c Leaf-mobile/touch.c $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(LDLIBS) -o $@


$(BUILD)/test-r39_difficulty_test: tests/r39_difficulty_test.c tests/fixtures/r39_difficulty.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_railway_test: tests/r39_railway_test.c tests/fixtures/r39_railway.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_story_test: tests/r39_story_test.c tests/fixtures/r39_story.h Tanuki/r39_story.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_foe_life_test: tests/r39_foe_life_test.c tests/fixtures/r39_foe_life.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_beast_phases_test: tests/r39_beast_phases_test.c tests/fixtures/r39_beast_phases.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_rewards_test: tests/r39_rewards_test.c tests/fixtures/r39_rewards.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_combat_test: tests/r39_combat_test.c tests/fixtures/r39_combat.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_mastery_test: tests/r39_mastery_test.c tests/fixtures/r39_mastery.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_travel_test: tests/r39_travel_test.c tests/fixtures/r39_travel.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_ledger_test: tests/r39_ledger_test.c tests/fixtures/r39_ledger.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_gear_test: tests/r39_gear_test.c tests/fixtures/r39_gear.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_ruins_test: tests/r39_ruins_test.c tests/fixtures/r39_ruins.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_merchants_test: tests/r39_merchants_test.c tests/fixtures/r39_merchants.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_shrines_test: tests/r39_shrines_test.c tests/fixtures/r39_shrines.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_discovery_test: tests/r39_discovery_test.c tests/fixtures/r39_discovery.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_construction_test: tests/r39_construction_test.c tests/fixtures/r39_construction.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_city_lots_test: tests/r39_city_lots_test.c tests/fixtures/r39_city_lots.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_physical_laws_test: tests/r39_physical_laws_test.c tests/fixtures/r39_physical_laws.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_numeric_functions_test: tests/r39_numeric_functions_test.c tests/fixtures/r39_numeric_functions.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_programmable_loom_test: tests/r39_programmable_loom_test.c tests/fixtures/r39_language_restarts.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_vm_restarts_test: tests/r39_vm_restarts_test.c tests/fixtures/r39_language_restarts.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_precise_physics_test: tests/r39_precise_physics_test.c tests/fixtures/r39_precise_physics.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_integrated_physics_test: tests/r39_integrated_physics_test.c tests/fixtures/r39_integrated_physics.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_civic_damage_test: tests/r39_civic_damage_test.c tests/fixtures/r39_civic_damage.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-r39_boss_replay_test: tests/r39_boss_replay_test.c tests/fixtures/r39_boss_replay.h $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libleaf-tanuki.a $(LDLIBS) -o $@

$(BUILD)/test-mod-material-gl: tests/mod_material_gl.c $(BUILD)/Leaf-gl/renderer.o $(BUILD)/Leaf-gl/png.o $(BUILD)/Tanuki/mod_material_render.o $(BUILD)/libleaf-tanuki.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(SDL_LIBS) $(LDLIBS) -o $@
$(BUILD)/test-mod-api8-ui: tests/mod_api8_ui.c $(GAME:%.c=$(BUILD)/%.o)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(SDL_LIBS) $(LDLIBS) -o $@
