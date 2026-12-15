/* Original MC68000 task handoff at the completed DOS exception boundary. */
#ifndef FUMAN_TASK_SWITCH_H
#define FUMAN_TASK_SWITCH_H
#include <stdint.h>

/* Packed canonical stack, not the public GET_PR management record.
 * All addresses/registers are 32-bit on the target. The resumed SSP is the
 * address immediately after this frame (78 bytes), after RTE consumes SR/PC.
 * An initial task frame therefore starts at INIT_SSP - TASK_SWITCH_BYTES.
 * Initialize every GPR, previous_node and completed_cookie to zero, then set
 * usp/sr/pc from the validated OPEN_PR arguments. Both SSP and PC must be even.
 */
#define TASK_SWITCH_BYTES 78U
#define TASK_SWITCH_USP_OFFSET 0U
#define TASK_SWITCH_D0_OFFSET 4U
#define TASK_SWITCH_NODE_OFFSET 8U
#define TASK_SWITCH_SR_OFFSET 72U
#define TASK_SWITCH_PC_OFFSET 74U
struct task_switch_frame {
    uint32_t usp;
    uint32_t d0;
    uint32_t previous_node;
    uint32_t completed_cookie;
    uint32_t d1_d7[7];
    uint32_t a0_a6[7];
    uint16_t sr;
    uint32_t pc;
} __attribute__((packed,aligned(2)));

/* Called with supervisor interrupts masked, on the outgoing task's own stack.
 * Do not call DOS/IOCS, block, or release/reuse the active stack here.
 * Save frame before choosing; return a valid canonical frame to restore.
 * Returning frame preserves this task; NULL also leaves this task selected.
 * A killed task must never be selected again. Defer freeing its active stack
 * until execution has transferred to a different stack.
 * The caller has already performed indos_node_leave. Scheduler eligibility
 * must reject active DOS/IOCS contexts and restore its own per-task OS
 * metadata before selecting a different frame. Suspended EXEC chains use
 * separately owned pool slots and per-task metadata. Assembly restores only the
 * saved previous DOS-node pointer, not process/INDOS/environment metadata.
 */
unsigned char *tasks_return(unsigned char *frame);

/* Assembly-only branch entry: SP points at the existing 70-byte DOS node.
 * Enter after indos_node_leave, before unlink/cookie/pop/movem/RTE.
 * This is a JMP/BRA destination, never JSR or an ordinary C call.
 */
void task_switch_return(void) __attribute__((noreturn));

/* Exclusive public TIMERDST resource: zero means acquired/already ours or
 * released/not ours; nonzero is the IOCS busy/error result. Neither helper
 * replaces an occupied timer. Stop calls IOCS only after our successful start.
 * C scheduler state must be initialized before start; defer final stop until
 * no task can remain dependent on this clock. A foreign caller reprogramming
 * our active timer is outside this exclusive-ownership protocol.
 */
int task_timer_start(void);
int task_timer_stop(void);

/* IRQ canonical frame has the same layout; previous_node is the interrupted
 * FUMAN_DOS_FRAME and completed_cookie is zero. Update time/wake bookkeeping
 * even if switching is unsafe. No DOS/IOCS calls or active-stack release here.
 * C must reject kernel/IOCS/reentrant contexts. For this initial 68000 policy,
 * eligible guest PC is [0x40000,0x00c00000), saved IPL is zero, and actual
 * INDOS state must be idle. This permits validated USER and SUP guest code;
 * saved SR.S alone does not establish safety. Returning the same frame (or
 * NULL) preserves the interrupted node pointer, all GPRs, USP, SSP, SR and PC.
 * An initial SUP task must carry validated SR=0x2000 and its own SSP.
 * TIMERDST's public RTE-entry/ack progression must be verified by own target
 * tests; this code never reads ROM instructions or adds a speculative MFP ack.
 */
unsigned char *tasks_return_irq(unsigned char *frame);
void task_timer_irq(void);

/* Supervisor-only ordinary C call at a caller-established cooperative safe
 * point (e.g. no-key console polling, never arbitrary disk/IOCS activity).
 * Preserves the suspended C activation and returns normally after selection
 * resumes it: all GPRs, USP, SR and JSR return PC are stored in canonical78;
 * restored SSP is the entry SSP + 4, equivalent to RTS. Does not count a tick.
 * Caller must suspend/restore INDOS and arrange per-task OS metadata around
 * this call. previous_node deliberately retains FUMAN_DOS_FRAME, which may
 * be nonzero for this explicit safe point. tasks_return must distinguish it
 * from an ordinary nested-DOS return and permit only validated forced yields.
 * The current active stack must remain allocated while this call is suspended.
 */
void task_switch_cooperate(void);
#endif
