# Special actions

Use [the special actions schema](../modding/special-actions.md) for a Gen 7 move upgrade or a battle-only form change. Put the array in `battle/special_actions.json`. Resolve all names from installed tables. Define any new rows first. Test with a matching item, a wrong item and a second attempt. Check the real party after battle. Include the same mod when replaying. Never bundle an extracted model or a converted player pack.

Use [the special actions page](../modding/special-actions.md). Put an array in `battle/special_actions.json`; the form entry is
`{"kind":"form","species":<starting form>,"item":<held item>,"result":<destination species>,"limit":<name>}`.

- Second kind (0.9.21): `{"kind":"mega","species":<base species>,"item":<held item>,"result":<existing Mega row of that species>}` (exactly these 4 keys): the item triggers a Mega that already exists (a pack's move-triggered Mega Rayquaza, or a mod's). Stone before move; uses the side's Mega; needs the Gen 5-7 pack + `mega_evolution`; not online, not XG. Chain with a `form` entry on the same item for base -> Mega -> own form.
- Resolve all names from the installed tables. Define the destination species row (stats, ability, model), the item and the starting form first (a custom Mega: [add-pokemon-moves-items.md](../modding/add-pokemon-moves-items.md#custom-mega-evolutions)).
- Mega, then a second form: `species` = the Mega's species row, `item` = its stone, `result` = the new row. The menu then shows a "Change Form" row after the Mega.
- The change runs before attacks, keeps HP, lasts through switches until battle end. Entries with the same `limit` name share one use per battle; a unique name is an independent limit.
- Not offered online. `kind` other than `form`, `mega` or `upgrade` is rejected. Duplicate species+item and form cycles reject the file.
- Test: matching item, wrong item, a second attempt, a switch out and back, the party after battle, a replay with the same mod. Never bundle an extracted model or a converted player pack.
