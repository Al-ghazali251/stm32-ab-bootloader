#include "bl_crc.h"

/*
 * CRC-32, bit by bit. Same result as Python's zlib.crc32().
 *   start value : 0xFFFFFFFF
 *   polynomial  : 0xEDB88320
 *   end         : invert all bits
 */
uint32_t bl_crc32(const uint8_t *data, uint32_t len)
{
    uint32_t crc = 0xFFFFFFFFU;

    while (len--)
    {
        crc ^= *data++;                      /* mix in the next byte */

        for (int i = 0; i < 8; i++)          /* process its 8 bits   */
        {
            if (crc & 1U)
            {
                crc = (crc >> 1) ^ 0xEDB88320U;
            }
            else
            {
                crc = crc >> 1;
            }
        }
    }

    return ~crc;
}
