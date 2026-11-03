/* miniaudio's implementation, compiled once (third_party/miniaudio). The
   options it is built with (MA_NO_ENCODING, MA_NO_FLAC) are set for the
   whole target in CMakeLists.txt, so every file sees the same header. */
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
