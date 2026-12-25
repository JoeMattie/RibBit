#pragma once

// True in a build that looks for threads that share data unsafely. That build is about a hundred times slower and has
// a time limit. The tests of the sound run on one thread, so there they try fewer cases. It is a macro, because the
// compiler on Windows warns about an if with a constant.
#if defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define IS_THREAD_CHECK true
#endif
#endif
#ifndef IS_THREAD_CHECK
#define IS_THREAD_CHECK false
#endif
