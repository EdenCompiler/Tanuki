# The Unfinished Covenant
R42's new-game route is an authored adventure, with a living economy and existing
world simulation rather than a random-seed scenario. The opening in the Quoted
Valley introduces the conflict between memory, law, and the two schools.

The four regional witnesses may be heard in any order. Local keepers and central
village residents can accept assignments, but the physical objectives are on
their respective atlas maps:
* Moonpetal Marches / Petal Archive — wake three sprouts;
* Whitepine Crown / Frost Watch — clear the watch guardians;
* Amber Steppe / Copper Obelisk — clear the courier's attackers;
* Lotus Fen / Memory Pool — light three scattered lanterns.

Witnesses discuss the recovered records and accept public testimony or protected
testimony. Two optional arcs involve grain distribution and the foundry's tools;
decisions update the actual village reputation, economy, and border stores.

The four witnesses unlock a council decision at Petalbrook. Three charters change
the law governing field-casting, suspicion, trust, and truce duration. The Bell
Court encounter then reveals the Redactor's order. The source shrine puzzles,
Moon Pool, Bunbuku's drum interaction, closing parenthesis, and Blight Heart open
the original Yamata-no-Kakko arena. SEAL is still required for all eight gaping
mouths. The ending reflects the chosen charter and leaves free exploration open.

State uses stable persistent world flags (accepted/ready/complete, choice,
charter, task activation) and actual world entities under the ordinary save
system. Regional completion restores spatial color; the last act restores the
Quoted Valley. Existing civics continue independently.

Design references:
* Henry Jenkins, *Game Design as Narrative Architecture*: https://electronicbookreview.com/publications/game-design-as-narrative-architecture/
* Michael Mateas and Andrew Stern, *Structuring Content in the Façade Interactive Drama Architecture*: https://users.soe.ucsc.edu/~michaelm/tenurereview/publications/mateas-aiide2005.pdf
* Bethesda developers, *Decrypting The Elder Scrolls*: https://gameinformer.com/b/features/archive/2010/12/26/decrypting-the-elder-scrolls?PostPageIndex=1

These informed spatial story beats, nonlinear local arcs and gate-based major
progression, not the copying of any quest, characters, or assets.

Regression: from the project root, run `sbcl --script tests/r42-campaign-smoke.lisp`.
It completes all four primary quests in reverse order using actual spell VM and
arena wave effects and checks the three policy consequences.
