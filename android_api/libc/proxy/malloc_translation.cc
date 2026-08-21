/*
 * Copyright (C) 2023 The Android Open Source Project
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

#include "malloc_translation.h"

#include <malloc.h>
#include <stdio.h>
#include <sys/types.h>

#include "berberis/guest_abi/function_wrappers.h"
#include "berberis/guest_abi/guest_params.h"
#include "berberis/guest_state/guest_state.h"

using MallocIterateCallback = void (*)(uintptr_t base, size_t size, void* arg);

// malloc_iterate is not declared in any public bionic headers.
extern "C" int malloc_iterate(uintptr_t base, size_t size,
                              MallocIterateCallback callback, void* arg);

namespace berberis {

// ssize_t native_bridge_malloc_info_helper(int options, char** buf_out, int* error);
void DoCustomTrampoline_native_bridge_malloc_info_helper(HostCode /*callee*/,
                                                         ProcessState* state) {
  // Note: we couldn't handle malloc_info here.  It has the following prototype:
  //   int malloc_info(int options, FILE *stream);
  // And it's really hard to deal with Guest type FILE on host.
  // Instead we capture the XML on the host side using open_memstream and return
  // the allocated buffer directly to the guest.
  using NativeBridgeMallocInfoHelper = ssize_t (*)(int options, char** buf_out, int* error);
  auto [options, guest_buf_out, guest_error] =
      GuestParamsValues<NativeBridgeMallocInfoHelper>(state);
  CHECK(guest_buf_out);
  CHECK(guest_error);
  char* host_buf = nullptr;
  size_t host_size = 0;
  FILE* fp = open_memstream(&host_buf, &host_size);
  if (fp == nullptr) {
    *guest_error = errno;
    auto&& [ret] = GuestReturnReference<NativeBridgeMallocInfoHelper>(state);
    ret = -1;
    return;
  }
  int res = malloc_info(options, fp);
  *guest_error = errno;
  fclose(fp);
  if (res == 0 && host_buf != nullptr) {
    *guest_buf_out = host_buf;
  } else {
    free(host_buf);
  }
  auto&& [ret] = GuestReturnReference<NativeBridgeMallocInfoHelper>(state);
  ret = (res == 0) ? static_cast<ssize_t>(host_size) : -1;
}

// struct mallinfo mallinfo(void);
// Using custom trampoline to handle struct return type.
void DoCustomTrampoline_native_bridge_mallinfo(HostCode /* callee */,
                                               ProcessState* state) {
  auto&& [ret] = GuestReturnReference<decltype(mallinfo)>(state);
  ret = mallinfo();
}

// Using custom trampoline to handle callback.
void DoCustomTrampoline_native_bridge_malloc_iterate(HostCode /* callee */,
                                                     ProcessState* state) {
  auto [base, size, guest_callback, arg] =
      GuestParamsValues<decltype(malloc_iterate)>(state);
  auto callback = WrapGuestFunction(guest_callback, "MallocIterateCallback");
  auto&& [ret] = GuestReturnReference<decltype(malloc_iterate)>(state);
  ret = malloc_iterate(base, size, callback, arg);
}

}  // namespace berberis
