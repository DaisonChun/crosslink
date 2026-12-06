#pragma once

// Keep every BrightOS target and UI surface on the same public version label.
#ifdef CROSSPOINT_VERSION
#undef CROSSPOINT_VERSION
#endif
#define CROSSPOINT_VERSION "BrightOS 1.1 Developer Beta"

#ifndef BRIGHTOS_OTA_HOST
#define BRIGHTOS_OTA_HOST "update.brightweb.top"
#endif
