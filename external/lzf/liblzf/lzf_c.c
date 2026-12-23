#include "lzf.h"

/* Minimal LZF encoder: emit literal runs only (control byte 0..31 = len-1).
 * Valid LZF stream, no back-references; GL trace is not enabled in this build. */
unsigned int lzf_compress(const void *const in_data, unsigned int in_len,
                          void *out_data, unsigned int out_len)
{
    const unsigned char *in = in_data;
    unsigned char *out = out_data;
    unsigned int pos = 0, chunk, i;

    if (out_len < in_len + (in_len + 31) / 32)
        return 0;

    while (pos < in_len) {
        chunk = in_len - pos;
        if (chunk > 32)
            chunk = 32;
        *out++ = (unsigned char)(chunk - 1);
        for (i = 0; i < chunk; ++i)
            *out++ = in[pos + i];
        pos += chunk;
    }
    return (unsigned int)(out - (unsigned char *)out_data);
}

unsigned int lzf_decompress(const void *const in_data, unsigned int in_len,
                            void *out_data, unsigned int out_len)
{
    const unsigned char *in = in_data;
    unsigned char *out = out_data;
    unsigned int pos = 0, opos = 0, ctrl, len, ref, i;

    while (pos < in_len) {
        ctrl = in[pos++];
        if (ctrl < 32) {
            len = ctrl + 1;
            if (pos + len > in_len || opos + len > out_len)
                return 0;
            for (i = 0; i < len; ++i)
                out[opos++] = in[pos++];
        } else {
            len = (ctrl >> 5) + 2;
            if (pos >= in_len)
                return 0;
            ref = opos - (((ctrl & 31) << 8) + in[pos++] + 1);
            if (opos + len > out_len)
                return 0;
            for (i = 0; i < len; ++i)
                out[opos++] = out[ref + i];
        }
    }
    return opos;
}
