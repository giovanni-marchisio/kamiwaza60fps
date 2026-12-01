#pragma once

// Set up the self-healing Present hook. Returns true on success.
bool PresentHook();

// Set up the Item hook (double-use fix). Returns true on success.
bool ItemHook();

// Tear down the Present hook (on DLL detach).
void PresentUnhook();
