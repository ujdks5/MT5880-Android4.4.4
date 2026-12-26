/*
 * Copyright (C) 2010 The Android Open Source Project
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

package org.conscrypt;

import java.security.Provider;

final class SSLContexts {
    static void register(Provider provider, String prefix) {
        provider.put("SSLContext.SSL", "mtx.conscrypt.OpenSSLContextImpl$TLSv13");
        provider.put("SSLContext.TLS", "mtx.conscrypt.OpenSSLContextImpl$TLSv13");
        provider.put("SSLContext.TLSv1", "mtx.conscrypt.OpenSSLContextImpl$TLSv1");
        provider.put("SSLContext.TLSv1.1", "mtx.conscrypt.OpenSSLContextImpl$TLSv11");
        provider.put("SSLContext.TLSv1.2", "mtx.conscrypt.OpenSSLContextImpl$TLSv12");
        provider.put("SSLContext.TLSv1.3", "mtx.conscrypt.OpenSSLContextImpl$TLSv13");
        provider.put("SSLContext.Default", "mtx.conscrypt.DefaultSSLContextImpl$TLSv13");
    }
}
