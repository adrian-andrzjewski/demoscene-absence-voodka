/* xz_decode.c - bounded single-call XZ/LZMA2 byte transform. */

#include "xz_decode.h"
#include "xz_decoder_runtime.h"

VoodkaXzStatus voodka_engine_xz_decode(const uint8_t *input,
                                      uint32_t input_size,
                                      uint8_t *output,
                                      uint32_t output_size) {
    struct xz_dec *decoder;
    struct xz_buf buffer;
    enum xz_ret result;

    if (!input || !output || input_size == 0 || output_size == 0)
        return VOODKA_XZ_INVALID_ARGUMENT;

    voodka_xz_workspace_reset();
    decoder = xz_dec_init(XZ_SINGLE, 0);
    if (!decoder) return VOODKA_XZ_WORKSPACE_EXHAUSTED;

    buffer.in = input;
    buffer.in_pos = 0;
    buffer.in_size = input_size;
    buffer.out = output;
    buffer.out_pos = 0;
    buffer.out_size = output_size;
    result = xz_dec_run(decoder, &buffer);
    xz_dec_end(decoder);

    if (result == XZ_BUF_ERROR)
        return VOODKA_XZ_OUTPUT_LIMIT_REACHED;
    if (result != XZ_STREAM_END)
        return VOODKA_XZ_INVALID_STREAM;
    if (buffer.in_pos != input_size)
        return VOODKA_XZ_TRAILING_INPUT;
    if (buffer.out_pos != output_size)
        return VOODKA_XZ_OUTPUT_SIZE_MISMATCH;
    return VOODKA_XZ_OK;
}
