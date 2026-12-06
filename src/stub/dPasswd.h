#pragma once

// Shows the "password protected archive" dialog.
// out must have room for 257 characters (256 character password + terminator; the legacy format uses only the first 32).
// Returns true when the user pressed OK.
bool askPassword(HWND owner, wchar_t *out);
