# The Four Roads — village economy

Four settlements now operate independent regional markets. They trade real
materials from the Satchel rather than acting as identical infinite supply menus.

| Village | Exports | Wanted imports | Character |
| --- | --- | --- | --- |
| Petalbrook | lantern dust, briar fiber | moon glass, iron scale | Orchard lantern guild |
| Sunreed | iron scale, folded paper | lantern dust, rice grain | Human caravan exchange |
| Whitepine | moon glass, rune stone | lantern dust, briar fiber | Human frost hearth market |
| Lotus Landing | rice grain, briar fiber, ink shards | folded paper, rune stone | Floating reed bazaar |

## Trading

Speak to the village Keeper or Merchant, finish their dialogue and choose
**Trade / finish**. Enter makes a single transaction. Tab switches Buy/Sell;
the pointer and keyboard share the same selection and action. Select goods by
name, check available stock, your bag, price, merchant funds, and next delivery.
The village stocks rice balls and ink pots too; merchants buy raw materials only.
The original traveling lore merchants still sell blessings and supplies.

- Negative reputation blocks commerce in that village. Familiarity tiers lower
  purchase prices by 10%, 20% or 35%.
- Prices depend on the local profile and remaining stock; scarce goods cost
  more. Exports are cheap at home and higher-value imports elsewhere.
- Buy transactions subtract mon, add one real item, reduce stock and increase
  merchant funds. Sell transactions remove an actual material, add mon,
  increase stock and reduce merchant funds. Both are atomic.
- An individual village begins with 100 mon of buying funds per delivery cycle.
  Crates hold at most 24 of a good. Finite stocks, available funds and inventory
  capacity prevent runaway same-village trading. The same-town bid is always
  below the minimum ask at the current reputation.
- A shipment refreshes the village stock and purse every 180 seconds of live
  world time. Menus do not advance the clock. Stock and purse persist until
  that delivery; they are saved alongside material inventory.
- Eight new renewable regional deposits (21 total) supply local export goods.
  Use Y near a resource node; gathering yields 3 and a little mastery XP.
- Markets have culturally distinct stalls with actual procedural display goods,
  roof colors and emblems. Their generated merchant resident follows its normal
  village routine.

## Example trade route

Gather orchard lantern dust, purchase an extra piece in Petalbrook, then visit
Whitepine once you have earned human trust. Whitepine values imported dust more
than Petalbrook charges for it. Sell the cargo, then reinvest in moon glass or
keep it for equipment recipes. Traveling and trading are alternatives to
farming only monsters.

## Code
- `tanuki/economy.lisp`: market profiles, ledger, prices, validation, atomic trade,
  restock timing and UI actions, independent of renderer.
- `tanuki/economy-ui.lisp`: hand-illustrated market folio, stock/price/quantity
  display, buy/sell tabs.
- `tanuki/frontier.lisp`: actual merchant residents, local stall model goods.
- `tanuki/gear.lisp`: regional resource deposits.
- `tests/economy-tests.lisp`: price spread, genuine cross-region trade, trust,
  spending bounds, stock depletions, saves and UI.
- `bin/market-showcase.lisp`: input-driven gameplay recording with cuts between
  staged travel destinations. Starting funds and prior Whitepine trust are
  setup; gathering, dialogue, transactions and inventory are live game actions.
