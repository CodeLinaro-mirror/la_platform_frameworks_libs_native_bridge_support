/*
 * Copyright (C) 2018 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <private/bionic_config.h>
#include <private/bionic_globals.h>

#include <stdio.h>

#include <async_safe/CHECK.h>
#include <async_safe/log.h>

#if !defined(LIBC_STATIC)
extern "C" void* native_bridge_calloc(size_t, size_t);
extern "C" void native_bridge_free(void*);
extern "C" void native_bridge_free_sized(void*, size_t);
extern "C" void native_bridge_free_aligned_sized(void*, size_t, size_t);
extern "C" struct mallinfo native_bridge_mallinfo();
extern "C" void* native_bridge_malloc(size_t);
extern "C" size_t native_bridge_malloc_usable_size(const void*);
extern "C" void* native_bridge_memalign(size_t, size_t);
extern "C" int native_bridge_posix_memalign(void**, size_t, size_t);
extern "C" void* native_bridge_realloc(void*, size_t);
extern "C" void* native_bridge_reallocarray(void*, size_t, size_t);
extern "C" int native_bridge_malloc_iterate(uintptr_t, size_t, void (*)(uintptr_t, size_t, void*), void*);
extern "C" void native_bridge_malloc_disable();
extern "C" void native_bridge_malloc_enable();
extern "C" int native_bridge_mallopt(int, int);
extern "C" void* native_bridge_aligned_alloc(size_t, size_t);

#if defined(HAVE_DEPRECATED_MALLOC_FUNCS)
extern "C" void* native_bridge_pvalloc(size_t);
extern "C" void* native_bridge_valloc(size_t);
#endif

extern "C" ssize_t native_bridge_malloc_info_helper(int options, char** buf_out, int* error);

static int native_bridge_malloc_info(int options, FILE* fp) {
  // FILE objects cannot cross architecture boundary!
  // We capture XML on the host via open_memstream() and write the returned buffer
  // directly to the guest FILE object here on the guest side.
  char* buf = nullptr;
  int error = 0;
  ssize_t size = native_bridge_malloc_info_helper(options, &buf, &error);
  if (size < 0) {
    CHECK(error != 0);
    errno = error;
    return -1;
  }
  int result = 0;
  if (buf != nullptr) {
    if (fwrite(buf, 1, size, fp) < static_cast<size_t>(size)) {
      result = -1;
    }
    free(buf);
  }
  return result;
}

static void malloc_init_impl(libc_globals* globals) {
  static const MallocDispatch malloc_default_dispatch __attribute__((unused)) = {
      native_bridge_calloc,
      native_bridge_free,
      native_bridge_free_sized,
      native_bridge_free_aligned_sized,
      native_bridge_mallinfo,
      native_bridge_malloc,
      native_bridge_malloc_usable_size,
      native_bridge_memalign,
      native_bridge_posix_memalign,
#if defined(HAVE_DEPRECATED_MALLOC_FUNCS)
      native_bridge_pvalloc,
#endif
      native_bridge_realloc,
      native_bridge_reallocarray,
#if defined(HAVE_DEPRECATED_MALLOC_FUNCS)
      native_bridge_valloc,
#endif
      native_bridge_malloc_iterate,
      native_bridge_malloc_disable,
      native_bridge_malloc_enable,
      native_bridge_mallopt,
      native_bridge_aligned_alloc,
      native_bridge_malloc_info,
  };

  globals->malloc_dispatch_table = malloc_default_dispatch;
  atomic_store(&globals->default_dispatch_table, &malloc_default_dispatch);
  atomic_store(&globals->current_dispatch_table, &malloc_default_dispatch);
}

// Initializes memory allocation framework.
// This routine is called from __libc_init routines in libc_init_dynamic.cpp.
__LIBC_HIDDEN__ void __libc_init_malloc(libc_globals* globals) {
  malloc_init_impl(globals);
}
#endif  // !LIBC_STATIC
