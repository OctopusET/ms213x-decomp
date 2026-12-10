/* MS2131 firmware, matching reconstruction: an HDMI_CONFIG_T colour space as a CSC_CTRL code.
 *
 * ONE VENDOR MODULE, split out of round 108's unsorted/2a46.c in round 117 (work/analysis/88).
 * One function:
 *
 *   0xECBF  csc_code  21 bytes
 *
 * A pure value map, no hardware; its one caller is csc_config (0xCD82), twice. The file keeps
 * its old name, which is the module name the link order uses (work/link/order.txt).
 *
 * WHY A MODULE OF ITS OWN. It builds the image's bytes only at OPTIMIZE(4) or (5): there C51
 * tests the parameter as MOV A,R7 / CJNE A,#k, the image's form, and from 6 up as CJNE R7,#k,
 * 19 bytes. Its map neighbours 0xEB29 and 0xF04C need 8 (usb_isr.c), so they were not
 * compiled with one directive set. c51partcheck admits the split.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(4,SPEED), no REGFILE; 5, LARGE and SIZE build the same.
 * MEASURED: against alternatives at 4 and 8: a switch (20 bytes), a conditional expression
 * (a different register allocation at 4, 16 bytes at 8), early returns (19, 15).
 */
#include "video.h"

/* The MS7210 SDK's ms7210drv_csc_config_output map, HD_CS_E (HDMI_CONFIG_T's codes) to the
 * register code, except that the SDK maps anything else to CSC_BYPASS and this to CSC_RGB. */
unsigned char csc_code(unsigned char cs)
{
    unsigned char r;

    if (cs == HDMI_YCBCR444)
        r = CSC_YCBCR444;
    else if (cs == HDMI_YCBCR422)
        r = CSC_YCBCR422;
    else
        r = CSC_RGB;
    return r;
}
