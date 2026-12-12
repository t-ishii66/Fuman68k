/* Explicitly linked in the kernel and host tests. A null context leaves
 * standalone file-core users on their existing descriptor policy. */
struct file_ctty_state;
struct file_ctty_state *file_ctty_active;
