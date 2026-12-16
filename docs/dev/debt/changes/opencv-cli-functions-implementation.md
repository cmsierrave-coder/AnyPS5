# libSceHttp

## add Functional

- [sceHttpAuthCacheExport and sceHttpAuthCacheImport](../../../core/libs/prx/libSceHttp/src/AuthCache.cpp) (libSceHttp) - export writes a host-defined binary blob (`APS5AU1`, little-endian length-prefixed fields) and import replaces the per-context auth cache with it; console serialization format, size limits and merge-vs-replace behavior are unmeasured. A null buffer queries the required size; short or oversized buffers return `ERROR_OUT_OF_SIZE`; malformed, truncated or unreadable buffers return `ERROR_INVALID_VALUE` and leave the cache unchanged. `sceHttpAuthCacheFlush` clears the stored entries. Closes when: measured on a PS5
- [sceHttpRequestGetAllHeaders](../../../core/libs/prx/libSceHttp/src/Options.cpp) (libSceHttp) - returns pointers to a per-request snapshot of headers added through `sceHttpCreateTemplate` and `sceHttpAddRequestHeader` and formats the request's content length as decimal ASCII; pointer lifetime across later mutations, exact short-buffer output behavior and console error precedence are unmeasured. Unmapped guest pointers return `ERROR_INVALID_VALUE` via `GuestCopyIn/Out_nid_no_patch`. Closes when: measured on a PS5
- [sceHttpDbgGetConnectionStat](../../../core/libs/prx/libSceHttp/Export.cpp) (libSceHttp) - delegates to `sceHttpGetConnectionStat`, validating initialization, destination pointer writability and live object id, and zeroing the 16-byte `HttpConnectionStat` structure under the offline backend. Closes when: measured on a PS5

# libSceLibreSsl

## add Functional

- [SSL_use_certificate_ASN1](../../../core/libs/prx/libSceLibreSsl/Export.cpp) (libSceLibreSsl) - validates negative lengths and the outer ASN.1 DER SEQUENCE header using the same error stack as `SSL_CTX_use_certificate_ASN1`, returning 0 with `ERR_R_ASN1_LIB` on invalid headers and throwing `NotImplemented_nid_no_patch` once a valid outer sequence reaches unimplemented X.509 decoding. Closes when: `d2i_X509` and SSL certificate attachment are implemented
