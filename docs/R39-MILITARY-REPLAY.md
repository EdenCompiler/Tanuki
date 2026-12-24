# 0.154 — Military AI and border-world parity

This release ports the original fictional R39 civic guard, supply, and border-front behavior. It does not introduce real-world military systems.

## Original source behavior

- Each settlement maintains a persistent aggregate troop ledger, limited by population, upkeep, weapons and armor. Recruitment, desertion and one-turn equipment shipments use the source equations. The ten original visible defender roles have stable identities, last positions, marked attacks and recovery deadlines across temporary deactivation, roster changes and save/load.
- Civic defenders execute their own source behavior rather than generic hostile monsters. They patrol the authored posts, respond to village alerts, select the original source-ordered hostile creature or a wildlife predator actively threatening a citizen, pursue, commit to a marked action and recover. Inactive arena phases pause civilian military simulation. Active and dormant citizen identities are recognized by the same wildlife threat lookup.
- Damage to a fictional civic area processes entities in original ID order, so a hall collapse or earlier defender casualty can deactivate later reserve roles. Armor, alarm, casualties, equipment costs, and guard state persist as in the source.
- Fronts move through standoff, skirmish, truce and withdrawal. Player aid, temporary armistice, trade blocking, supply pressure, aggregate casualties and history records retain their original ordering and semantics.
- Border camps and visual-only formations now use the original phase, culture, relative placement and equipment states. The connected soldier rig includes independent armored/unarmored and equipped/unequipped versions and bounded pose sharing for remote actors.

R39's original conflict system is **an aggregate border-front simulation**, not a separate siege/territorial conquest engine. Independent fortress sieges, territorial marching campaigns and new formation-command mechanics would be new features, not missing Lisp behavior. This build does not silently introduce them into the parity mode.

## Verification

- 360 full original civic turns: 49,680 numeric faction fields compared, zero mismatches. Military economy, all equipment shipment liabilities, artifact logistics, supply, border tension/phase/control, losses and truces retain source behavior.
- 259 original war archive records matched exactly in text, ordering, date and typed subject; 123 source phase landmarks fit the existing archive. Save/recruitment restores an inactive guard's position, HP and marked action.
- 280 civic/military damage cases, 160 original target comparisons and a source area-effect replay verify original roster deactivation. 
- 350/350 source guard positions and yaw, 350/350 marked-target windup/cooldown states, and 350/350 damage outcomes, including armed and unarmed patrol/target cases, source-order enemies and dormant-citizen threats; distant-foe stun verified in integration.
- 96 source camp formation samples, 24 visible equipment variants, and remote pose cache comparison across six cultures.
- v63 appends the per-role guard simulation snapshot. Existing v62 and earlier save layouts remain accepted. 
- All 142 selected regression suites passed, including source movement and both old and new save checkpoints.
- Mobile preview uses the same application ID and signing certificate as 0.152–0.153; physical phone performance is not measured in this release.

Native actor pools and the 192-entry historical-landmark capacity remain bounded. Original controlled replay is evidence of the covered mechanics, not a proof of arbitrary save histories beyond those bounds.
