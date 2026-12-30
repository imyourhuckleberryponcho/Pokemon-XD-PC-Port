# Local authoring tools

Room Builder reads the disc's base room and edits `objects/<archive>.json` in a local mod. Supported edits cover people and chests. Save also merges one-bit declarations in `data/story_flags.json` under `add.flags` for chest flags and the sample visitor. Other object groups are preserved. Use [the object schema](../modding/story-objects.md). Script Lab opens `scripts/<name>.luau` in the selected local mod. Use a stem of 1–40 ASCII letters, digits or underscores, a script up to 64 KiB for trials and a manifest with `"scripts":true,"script_api":1`.

Example of a visitor's `"talk_lua":"visitor_gift"` callback

```lua
story_function("visitor_gift", function()
  if flag("gift_taken") == 0 then
    local reward = give_item(ITEM.SUPER_POTION, 1)
    if reward.status == "ok" then
      set_flag("gift_taken", 1)
      notice("Here you go!")
    end
  end
  return 1
end)
```

Each trial uses a new sandbox and calls the named story function with three zeros. It simulates named flags, notices, item rewards and checks by item ID, battle requests, and a chosen previous battle result. ITEM.SUPER_POTION is 22. The returned reward table has status, given and left. Normal starts empty, Bag full refuses all, Already taken starts with gift_taken = 1. The event list is limited to 100 calls.

Use Visual event for the gift example or a new script. Its graph metadata is stored as a comment in the generated `.luau`. Hand-edited Luau remains editable in the source view. Saving an event declares its mod flags and enables scripts in `mod.json`. Connect each outcome in the Step pane. A successful `start_battle` returns before the game starts the battle. Check the outcome with `battle_result` in a later story function. Select a call in Run history to highlight its source step.

## Linked room designs

The editor writes generated room recipes under `rooms/<floor>/room.json`. On Save room in a standalone destination, local authoring records in `room_builder_links` update generated destinations, used imports and arrival geometry. Keep these records outside mods and ZIPs. Relink legacy or installed snapshots explicitly. Check the save status and walk both directions before packing. Imported props accept GLB directly. The desktop launcher can use installed Blender for .blend, FBX, OBJ and separate glTF scenes.

Use the graph departure picker to connect existing secondary rooms. Rebuild all local floor references when retitling. Save reusable furniture selections in the editor's furniture groups library. Only `room-part-cleanup` marks a candidate for interactive backup. Unused and duplicate notes alone are advisory. Revalidate before moving, keep backups outside mods and never overwrite a restore destination.
