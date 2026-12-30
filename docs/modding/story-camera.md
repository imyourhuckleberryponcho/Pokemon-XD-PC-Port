# A visitor arrives in Agate Village

Use **Mod Tools → Room Builder**, select your local script mod, load `M3_out` and aim at the dock. **Add camera key** captures this view. Rotate or zoom and add a second key. Drag **Key time** to change its arrival tick and scrub **Preview**. **Reset view** restores the editor's initial framing. These are approximate orthographic views. The game uses its own lens and the selected targets.

Choose the floor number under **On room entry** (132 for Agate Village). Check **Once per save** or leave it unchecked to replay on each normal arrival. **Create arrival script** writes a new `scripts/arrival_M3_out.luau` and opens its source in Script Lab. It refuses to replace an existing script. Save edits there, then test on a spare playthrough. The gift sandbox cannot play a scene. Later changes to the keys are temporary until exported. Keep a copy of the script before starting another version.

## Add a moving guest

Add a stationary person named `landing` at the destination in the same mod. Give the person a model and a valid talk function. Keep normal travellers on their walking routes. For a short demonstration near the dock, use a model with idle motion 3 at (-107, 0, 171). Replace the generated camera call inside the arrival function with this example. Use your own model's flight and landing motion numbers in the last column when available.

```lua
local ok = story_scene{
  floor = 132, actor = "landing", return_ticks = 30,
  path = {
    {0, -67, 60, 171, 0, 3},
    {20, -102, 48, 171, 1, 3},
    {40, -107, 0, 171, 1, 3},
  },
  camera = {
    {0, -17, 60, 281, 0, -127, 18, 171},
    {40, -107, 50, 271, 1, -127, 18, 171},
    {60, -107, 50, 271, 0, -127, 18, 171},
  },
}
if ok then notice("The visitor has landed.") end
```

The first number is the tick. Repeat a position to hold it. The fifth number selects straight movement (0) or a smooth start and stop (1). The camera holds for 20 ticks and then returns to the usual view. Player 1 can skip with B or Start. Let the function return before starting another scene. The actor is a visual stand-in during the path. Its normal place and collision remain at the landing spot. See [the call reference](../modding-ai/story-camera.md).
