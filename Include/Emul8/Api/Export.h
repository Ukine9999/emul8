#pragma once

#if defined(_WIN32)
#if defined(EMUL8_SHARED_LIBRARY)
#if defined(EMUL8_BUILDING_LIBRARY)
#define EMUL8_API __declspec(dllexport)
#else
#define EMUL8_API __declspec(dllimport)
#endif
#else
#define EMUL8_API
#endif
#else
#define EMUL8_API
#endif
