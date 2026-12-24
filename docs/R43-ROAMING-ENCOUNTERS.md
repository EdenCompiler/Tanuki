# R43 roaming encounters

The authored world remains fixed. Runtime encounters choose from seven templates
using habitat, magic rank, daylight/danger and a persisted encounter sequence.
The scheduler checks once every 1.25 adventure-clock seconds, with a longer
22–37 second encounter cooldown, 95-second regional cell cooldown and bounded
32-cell history. It chooses dry, collision-clear nearby positions outside
settlements, sanctuary, quest contacts, arenas and dungeon entrances. No new
entire-world generation is introduced. There are at most six roaming actors
and four nearby foes at spawn; distant completed encounters are retired.

Wolves and boars have distinct gameplay brains and articulated models.
A hungry ecological wolf retains its native identity when it becomes
fightable; its bite is now a windup, committed movement/contact and recovery,
not a direct proximity health deduction. Wounded survivors return to the
ecosystem with the same ID and health; ecological deaths are recorded without
resurrection or reward exploitation. Native foes remain part of the same
combat registry and player damage/defense loop.

Design reference: Bethesda's documented *Starfield* Creation Kit
[Radiant Story](https://starfield.creationkit.bethesda.net/Category%3ARadiant_Story),
[Story Manager](https://starfield.creationkit.bethesda.net/Story_Manager), and
[Reference Alias](https://starfield.creationkit.bethesda.net/Reference_Alias)
describe conditional story events, selection and runtime references. These
documents describe a newer implementation, not evidence of Skyrim's exact
implementation; Tanuki uses independent bounded encounter templates and its
existing immutable world registry.
