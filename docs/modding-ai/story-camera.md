# Story camera and decorative motion

`scene_on_entry(name) -> boolean` requests one local story function during `on_room_ready` mode 0. The first accepted request runs on the floor's own task after initialization with (floor, 0, 0). The return value acknowledges the request. Mode 1, battle returns, CONTINUE, duplicate requests and calls outside that hook return false. Use a named one-bit flag in data/story_flags.json for once-per-save behavior.

```lua
on_room_ready(function(id, mode)
  if id == 132 and mode == 0 and flag("arrived") == 0 then
    scene_on_entry("dock")
  end
end)
story_function("dock", function(id)
  local ok = story_scene{floor=id, return_ticks=30,
    camera={{0,-17,60,281,0,-127,18,171},{40,-107,50,271,1,-127,18,171}}}
  if ok then set_flag("arrived", 1) end
  return ok and 1 or 0
end)
```

`story_scene{floor, camera?, actor?, path?, return_ticks?} -> boolean` blocks only in a story function. Requires the current floor ID and at least one track. Uses integer room coordinates. Each supplied list has 1–64 rows starting at tick 0 with strictly increasing ticks through 3600. Include any generated hold and return keys in those limits. A shorter track holds its final position. Ease is 0 for linear or 1 for smoothstep into the key.

* camera row = {tick, eyeX, eyeY, eyeZ, ease, targetX, targetY, targetZ}. Rejects coincident or vertical directions at sampled ticks. Optional return_ticks (1–600) eases to the original view.
* path row = {tick, x, y, z, ease, motionIndex}. Set actor to the name of a stationary person defined by this mod on this floor with no move script. Its motion index must exist on the loaded model. Movement is visual. Place the actual object at the endpoint.

True means finished or skipped (controller 1 B or Start on a new press). Advance dialogue once in the caller. False means invalid, busy, unavailable or interrupted. Do not set the completion flag on false. See [the combined example](../modding/story-camera.md).
