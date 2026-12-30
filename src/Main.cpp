#include "Core/PhotoStudio.h"
#include "Core/Version.h"
#include "External/xpl_api.h"

XPL_EXPORT const char* XPL_GetName(void) { return PHOTOSTUDIO_NAME; }
XPL_EXPORT const char* XPL_GetVersion(void) { return PHOTOSTUDIO_VERSION; }
XPL_EXPORT bool XPL_Initialize(const char*) { return photostudio::Initialize(); }
XPL_EXPORT void XPL_Tick(void) { photostudio::Tick(); }
XPL_EXPORT void XPL_Shutdown(void) { photostudio::Shutdown(); }
