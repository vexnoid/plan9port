# plan9fork

A fork of [plan9port](https://github.com/9fans/plan9port), a port of
many Plan 9 libraries and programs to Unix. Most changes are in acme
and the programs around it.

## Installation

Run `./INSTALL`; see `install.txt` or install(1) for details. After a
successful install, `9 man 1 intro` lists the man pages for new
features and differences from Plan 9.

acme now needs a mouse with a scroll wheel and side buttons.

## What differs from upstream

**Markup.** Each acme window has a `markup` file through which a
client sets fonts and colors on ranges of the body, raises or lowers
text, and draws lines over, through or under it, for syntax
highlighting, colored diffs and the like. Fonts may be any height. The
markup is kept on the file, so it follows the text through edits and
undo. See acme(4) and frame(3).

**Input.** Undo and redo are on the side mouse buttons. Scrolling is
only on the scroll bar, where the wheel replaces buttons 1 and 3, and
the wheel over a layout box expands or shrinks the tag. Buttons 2 and
3 chord to pass the snarf buffer as an argument. Reverse search, the
Up, Down, Page Up, Page Down, Home and End keys, and button remapping
with Ctrl and Alt are gone.

**Tags.** Tags are plain text with their own undo, and acme no longer
rewrites their commands. Selections in them survive Get, Dump and
Load. Windows can be marked scratch.

**Dump.** Dumps now keep scroll position, tag selections and event
windows with their content and zeroxes. The default file is `adump`.

**Events.** Event text is never cut off at 256 characters, a chorded
argument can be written back to acme, and clients can answer events
while mouse buttons are still held.

**Commands.** Added Pack, and Get on files. Snarf is now Copy. Removed
Undo, Redo, Local, ID, Abort, Send (win does it), URL and include
handling, acme `-b`, `-D` and `-r`, acme's Mail, and netfiles.

There are also many smaller fixes to acme, devdraw, Edit addresses,
win, sed, ls and libframe; see `git log`.
