/* Android 4.4 Skia compatibility stubs for libjpeg-turbo 3.2.2.
 *
 * The legacy libjpeg 6b Android fork provided private Huffman-indexed random
 * access for BitmapRegionDecoder. libjpeg-turbo has no equivalent internal
 * API; returning FALSE from jpeg_build_huffman_index makes Skia fall back to
 * standard full decode while keeping all symbols resolved.
 */
#include <stddef.h>
#include <stdio.h>
#include "jpeglib.h"

GLOBAL(boolean)
jpeg_build_huffman_index(j_decompress_ptr cinfo, huffman_index *index)
{
  (void)cinfo;
  (void)index;
  return FALSE;
}

GLOBAL(void)
jpeg_create_huffman_index(j_decompress_ptr cinfo, huffman_index *index)
{
  (void)cinfo;
  if (index) index->private_state = NULL;
}

GLOBAL(void)
jpeg_destroy_huffman_index(huffman_index *index)
{
  if (index) index->private_state = NULL;
}

GLOBAL(boolean)
jpeg_start_tile_decompress(j_decompress_ptr cinfo)
{
  (void)cinfo;
  return FALSE;
}

GLOBAL(void)
jpeg_init_read_tile_scanline(j_decompress_ptr cinfo, huffman_index *index,
                             int *start_x, int *start_y, int *width, int *height)
{
  (void)cinfo;
  (void)index;
  if (start_x) *start_x = 0;
  if (start_y) *start_y = 0;
  if (width) *width = 0;
  if (height) *height = 0;
}

GLOBAL(JDIMENSION)
jpeg_read_tile_scanline(j_decompress_ptr cinfo, huffman_index *index,
                        JSAMPARRAY scanlines)
{
  (void)cinfo;
  (void)index;
  (void)scanlines;
  return 0;
}

GLOBAL(void)
jpeg_configure_huffman_decoder(j_decompress_ptr cinfo, void *offset)
{
  (void)cinfo;
  (void)offset;
}

GLOBAL(void)
jpeg_get_huffman_decoder_configuration(j_decompress_ptr cinfo, void **offset)
{
  (void)cinfo;
  if (offset) *offset = NULL;
}

GLOBAL(void)
jpeg_configure_huffman_index_scan(j_decompress_ptr cinfo, huffman_index *index,
                                  int scan_no, int offset)
{
  (void)cinfo;
  (void)index;
  (void)scan_no;
  (void)offset;
}

GLOBAL(JDIMENSION)
jpeg_read_scanlines_from(j_decompress_ptr cinfo, JSAMPARRAY scanlines,
                         int line_offset, JDIMENSION max_lines)
{
  (void)cinfo;
  (void)scanlines;
  (void)line_offset;
  (void)max_lines;
  return 0;
}
