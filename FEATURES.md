# MX Simulator Editor: features

Extra tools for MX Simulator's track editor, in a panel at the top right. Offline only. Show Hotkeys (under VIEW)
lists every key the mod adds.

## Curves
- Draw curved gradients on the map with points and handles (Alt: a sharp corner, Ctrl: delete a point).
- New, Delete, Duplicate and Save Curves; Shift+drag moves a whole curve.
- Settings: Inner and Outer width, Bank, Strength, Bake As, SubMode, Path Change, Granularity. Shows Length and
  Tightest Turn.
- Bake Side: Both, Left or Right (the line becomes that side's edge).
- Ease Plain Points smooths where a straight meets a bend.
- Profile graph: edit points, Segment Type, Flatten, Set From Terrain (Sharp keeps lips and edges crisp).
- Live Preview, then Apply To Ground as one undo step.
- Curve presets. Undo / redo for curve edits (Ctrl+Z, Ctrl+Y).
- Curves are shared with MX Simulator Tools.

## Gradients
- Gradient Length: Locked, Extend or Stretch.
- Shift+drag a gradient's line to move it.
- Delete Gradient (or Del), with Undo Delete.
- Gradient group: Ctrl+click or Ctrl+drag a box around gradients and curves, then move, turn (drag the ring, or `,` `.`
  for 1°, Shift for 15°) or delete them together.
- Export a gradient, then place saved gradients anywhere on the map, or put one back where it was. Rename saved
  gradients.
- Radial Sweep from 30° to 360°, either direction.
- Berm Preview: see what Radial Add will do first.
- Move a range of profile points at once (Shift+click the start and end, then drag), snapping to Granularity.

## Profile sections
- Save part of a profile (a jump, a table top) and paste it onto any gradient or curve. Rename, delete, undo delete.

## Brush
- Shapes: Circle, Square, Oval, Triangle, with angle, width and lean.
- Brush size in feet, the same at any zoom.
- Brush presets. Smooth uses the brush shape too.

## Statues
- Statue group: Ctrl+click or Ctrl+drag a box; group statues get gold rings.
- Drag one to move the whole group.
- Turn the group as one: drag the ring, or `,` `.` for 1°, Shift for 15°.
- Snap to Gradient for the group or one statue (`g`).
- Duplicate the group to the mouse (`d`) or beside it.
- Size: scale by a percentage, or Width, Height and Length separately. Real Size undoes it.
- Height slider (-50 to 50 ft above the ground) for one statue or the whole group.
- Lock Height: moved statues keep their height instead of following the ground.
- Linked pieces from MX Simulator Tools move, snap and copy as one.
- Click a statue to see its texture name.
- Ctrl+Z undoes moves, turns, snaps, copies, heights and sizes.

## Decals
- Drag corners to scale, sides to stretch, the handle to rotate (Shift and Alt change the steps).
- `[` `]` scale by 10%, `{` `}` by 1%.
- Delete Decal, with undo.
- Hide every decal using an image, then show them again (they always come back before a save).
- Click a decal to see its texture name and size.

## Billboards
- The Height slider goes up to 150 ft instead of 50.

## View and panel
- Mouse wheel zoom, centred on the cursor.
- Ground Grid every 5, 10, 25, 50 or 100 ft.
- Fold panel groups by clicking their header; the panel scrolls when it's long.
- Rename presets, sections and saved gradients right in their row.
- Settings are remembered between sessions.

## Install and safety
- One setup file, no admin needed. The game's own folder is never changed.
- Installs to `C:\Users\<your name>\AppData\Local\MX Simulator Editor` (type `%LOCALAPPDATA%\MX Simulator Editor`
  in File Explorer's address bar to open it). Your tracks stay where they always are, in
  `%LOCALAPPDATA%\MX Simulator`.
- The **MX Simulator Editor** shortcut opens the editor with the tools. That copy can't go online at all.
- Your normal MX Simulator shortcut and server join links play online as usual. Nothing to uninstall.
- Works with shader mods such as MXS Remastered.
- Never changes the game's files; previews are removed before every save.
- Statues and decals need the 2026-05-14 snapshot; the other tools also work on 1.0 and the 2025-03-26 snapshot.
- Can link with MX Simulator Tools for live editing from the app.
