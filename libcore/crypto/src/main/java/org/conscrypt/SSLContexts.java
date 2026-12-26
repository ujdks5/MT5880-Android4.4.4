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
        final String classOpenSSLContextImpl = prefix + "OpenSSLContextImpl";
        provider.put("SSLContext.SSL", classOpenSSLContextImpl);
        provider.put("SSLContext.SSLv3", classOpenSSLContextImpl);
        provider.put("SSLContext.TLS", classOpenSSLContextImpl);
        provider.put("SSLContext.TLSv1", classOpenSSLContextImpl);
        provider.put("SSLContext.TLSv1.1", classOpenSSLContextImpl);
        provider.put("SSLContext.TLSv1.2", classOpenSSLContextImpl);
        provider.put("SSLContext.Default", prefix + "DefaultSSLContextImpl");
    }
}
