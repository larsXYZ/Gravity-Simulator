# Several Object Info windows

Status: **IDEA** (2026-12-31), for v1.6, together with [viewports.md](viewports.md) (step 4 of [v1.6-plan.md](v1.6-plan.md)). Nothing is built.

User: "Is there a reason for why the object info tool couldnt spawn multiple windows?" Then: "add it to the 1.6 plan and link it to the viewport".

## What the player sees
- A click on an object works as today and uses the same window again.
- A small pin on the window keeps it. The next object clicked opens in a new window. So there are several only when asked for, for example to compare two worlds.
- The window clicked last is the active one. All that belongs to "the object in Object Info" follows it: orbit, Lagrange points, Roche limit, line and distance to the partner, cyan trail, edit panel, Follow and F. The others only show their rows.

## Together with the viewports
A pinned window and a viewport are both a window that belongs to one object. So one kind of window, with two parts that can each be shown or not:
- the rows of Object Info (pinned window),
- the live picture ("Keep in view").

They share: which object they belong to, what happens when it ends ("(gone)" in the title), place, moving, closing, F1, reset and load, and the limit of four.

## How
- Split `ObjectInfo` into the window (rows, size, position) and the selected object (partner, trail, layers). Today it is both.
- First G5 (any number of sections), then this split, then the viewports on the same window.
- Size: medium. Main risk: everything that asks `ObjectInfo` for "the" object.

## Questions for the user
1. One window with both rows and picture, or two separate ones that can lie side by side? Recommended: one window, the picture above the rows.
2. A tall window takes much of 800x600: let a pinned one fold up to its title and picture? Recommended: yes.
3. Do several windows come back when a scene is loaded? Recommended: no, as for the viewports.
