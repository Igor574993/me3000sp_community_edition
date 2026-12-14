;********************************************************************************************************
; strcat (ARM microlib, hand-written assembly in the library)                  0x57CF8 .. 0x57D11
; char *strcat(char *dst, const char *src): skip to the end of dst, then copy src with its NUL.
; r0 is not restored: the function returns the end of the result, callers ignore it.
;********************************************************************************************************
        EXPORT  strcat

        AREA    |.text|, CODE, READONLY, ALIGN=2
        THUMB

strcat
        B       %FT1
0       ADDS    r0, r0, #1
1       LDRB    r2, [r0, #0]
        CMP     r2, #0
        BNE     %BT0
        NOP
2       LDRB    r3, [r1], #1
        STRB    r3, [r0], #1
        CMP     r3, #0
        BNE     %BT2
        BX      lr

        END
