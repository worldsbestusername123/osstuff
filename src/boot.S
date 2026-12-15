.global _start
_start:
    la sp, _stack_top    /* 1. Give the CPU its stack memory */
    call kmain           /* 2. Jump into our C function! */
    j .                  /* 3. Loop forever if kmain ever finishes */
