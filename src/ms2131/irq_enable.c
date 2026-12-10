/* MS2131 firmware, matching reconstruction: the global interrupt enable.
 *
 * THE MODULE unsorted/2a1a.c of the round 113 partition (work/plan/r113/partition.tsv,
 * work/analysis/88-the-partition-map.md; interrupt setup in work/analysis/16-firmware-plan.md),
 * one function:
 *
 *     0xF108  irq_enable   3   SETB EA
 *
 * One caller, the one instruction thunk 0xF0F9 (LJMP 0xF108). The three bytes are all it
 * proves.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE, the row's.
 * MEASURED: round 117: OPTIMIZE 0, 8 and 9, SMALL and LARGE, the same three bytes.
 *
 * NOTHING IS WRITTEN UNNATURALLY here.
 */

sfr IE = 0xA8;
sbit EA = IE ^ 7;

/* 0xF108, 3 bytes. Enable interrupts globally (EA); main runs it once, through
 * intr_resume, after bring up. */
void irq_enable(void)
{
    EA = 1;
}
