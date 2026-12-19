
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#if defined(MIXFRAME_STATIC)

#define MIXFRAME_API

#elif defined(MIXFRAME_BUILD_DLL)

#define MIXFRAME_API __declspec(dllexport)

#else

#define MIXFRAME_API __declspec(dllimport)

#endif
