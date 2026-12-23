#include "hub_style.hpp"
#include <zelda3ds/hub_style.h>

namespace {

// The console runs no constructors of globals.
#ifdef ZELDA3DS_MAJORA
constinit zelda3ds::hub::Style style{zelda3ds::hub::Majora};
#else
constinit zelda3ds::hub::Style style;
#endif

}

extern "C" void *zelda3ds_hub_style(void) { return &style; }
