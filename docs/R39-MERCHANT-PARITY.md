# R39 merchant and dialogue progression (0.129)

Bunbuku, Ume, Gama, Kon, Daruma and Fukuro now use the original dialogue branches rather than abbreviated generic text. Speaker changes (including Cho and Poko) are retained. First meetings are remembered when dialogue ends, and the four margin characters award praise only once. Moon Pool unlocks Bunbuku's persistent gliding leaf gift, while closing the Serpent opens his Margins dialogue. Holding jump in the air uses the existing gliding motion after the gift. Bunbuku and Kon open a touch-compatible native shop.

The five original offers use the same mon/praise currencies, price tiers, rank restrictions, purchase limits and bag capacities as Lisp. Heart purchases affect actual durability and the HUD, Deep Inkwell increases brush capacity, and Sharpened Claws adds the native equivalent of a source damage point to claw and direct spell attacks. Existing gear and combat systems remain in place. The source dialogue exporter invokes the real original NPC functions, and the transaction fixture executes the original `buy-offer` for 81 purchases/rejections over ranks 1, 3 and 5.

Save v50 appends purchase and conversation state; previous supported versions still load. The source-focused story sequences and full visual/cinematic equivalence are separate work.
