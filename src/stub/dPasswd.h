#pragma once

// Shows the "password protected archive" dialog.
// out must have room for 33 characters (32 character password + terminator).
// Returns true when the user pressed OK.
bool askPassword(HWND owner, wchar_t *out);
