/* rcore.c of the pinned raylib, unchanged, and one function of ours beside it.
   src/native/raylib.cmake compiles this file in the place of rcore.c.

   DESIGN: raylib 6.0 keeps the flags of a window past CloseWindow. SetConfigFlags
   only adds flags. ClearWindowState needs an open window and leaves
   FLAG_WINDOW_HIGHDPI and FLAG_MSAA_4X_HINT, so no function of raylib gives the
   next window without them. The flags stand in `CORE`, whose type rcore.c alone
   declares. A file of its own would need a copy of that layout, which a new
   release could change in silence. A change of the source would be a patch, which
   no library here gets. Including the source keeps it byte for byte as released,
   and the compiler reads the layout. T921 of docs/audit/tests-findings.md.

   DESIGN: the source comes first and needs nothing of ours. This file compiles
   with the warning flags of raylib, as every file of the library does. The recipe
   also checks it under ANTIC_C_WARNINGS, with raylib as a system header, so that
   check reads the lines below alone. */

#include "rcore.c"

void anti_rt_raylib_clear_flags(unsigned int flags);

/* Take `flags` from those that the next window of raylib gets. No window is open.
   anti.graphics calls it, and no header of raylib names it, so anti.raylib does
   not have it. */
void anti_rt_raylib_clear_flags(unsigned int flags)
{
    FLAG_CLEAR(CORE.Window.flags, flags);
}
