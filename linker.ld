ENTRY(_start)
SECTIONS {
    . = 0x80200000;          /* Put our OS at address 0x80200000 */
    .text : { *(.text*) }    /* Put our code here */
    . += 0x4000;             /* Leave 16KB of empty RAM for the stack */
    _stack_top = .;          /* Name the end of that empty RAM "_stack_top" */
}
