/*======================================================================*
    Copyright (c) 2015-2023 DTS, Inc. and its affiliates.

    Redistribution and use in source and binary forms, with or without
 modification, are permitted provided that the following conditions are met:

    1. Redistributions of source code must retain the above copyright notice,
 this list of conditions and the following disclaimer.

    2. Redistributions in binary form must reproduce the above copyright notice,
    this list of conditions and the following disclaimer in the documentation
    and/or other materials provided with the distribution.

    3. Neither the name of the copyright holder nor the names of its
 contributors may be used to endorse or promote products derived from this
 software without specific prior written permission.

    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
    DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
 FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *======================================================================*/

/**
 * IABMutex.h
 *
 * @file
 */

#ifndef __IABMUTEX_H__
#define __IABMUTEX_H__
#include "IABDataTypes.h"
#ifdef MT_RENDERER_ENABLED

#include <cassert>
#include <pthread.h>

namespace SMPTE {
namespace ImmersiveAudioBitstream {

// Asserts that a pthread call succeeded. The (void) keeps the return value
// from being reported as unused when assert is compiled out (NDEBUG).
inline void checkPthread(int retval) {
  assert(retval == 0);
  (void)retval;
}

/**
 *  Representations of the Mutex and Condition variable classes
 * for use ny multi threaded IAB renderer entities.
 *
 */
class IABMutex {

public:
  // Wrapper for pthread_cond_t
  class IABCondition {
  public:
    IABCondition() { checkPthread(pthread_cond_init(&condVar_, NULL)); }
    ~IABCondition() { checkPthread(pthread_cond_destroy(&condVar_)); }
    void signal() { checkPthread(pthread_cond_signal(&condVar_)); }
    void broadcast() { checkPthread(pthread_cond_broadcast(&condVar_)); }
    void wait(IABMutex &mutex) {
      checkPthread(pthread_cond_wait(&condVar_, &mutex.mutex_));
    }

  private:
    pthread_cond_t condVar_;
  };

  IABMutex() { checkPthread(pthread_mutex_init(&mutex_, NULL)); }
  ~IABMutex() { checkPthread(pthread_mutex_destroy(&mutex_)); }
  void lock() { checkPthread(pthread_mutex_lock(&mutex_)); }
  void unlock() { checkPthread(pthread_mutex_unlock(&mutex_)); }

private:
  pthread_mutex_t mutex_;
};
} // namespace ImmersiveAudioBitstream
} // namespace SMPTE

#endif // MT_RENDERER_ENABLED

#endif // __IABMUTEX_H__
