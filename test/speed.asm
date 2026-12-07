; SPEED.COM: how fast the CPU runs, as a CPU-timed DOS game would see it.
; Counts how many times a fixed delay loop (LOOP 1000 times) runs in one
; second (18 BIOS ticks) and prints the count. nasm -f bin -o SPEED.COM
        org 100h
        push ds
        xor ax, ax
        mov es, ax
        mov ax, [es:46Ch]
.sync:  cmp ax, [es:46Ch]          ; start on a tick edge
        je .sync
        mov bx, [es:46Ch]
        add bx, 18
        xor si, si                 ; count, 32-bit in DI:SI
        xor di, di
.outer: mov cx, 1000
.inner: loop .inner
        add si, 1
        adc di, 0
        mov ax, [es:46Ch]
        cmp ax, bx
        jne .outer
        pop ds
        ; print DI:SI in decimal
        mov ax, si
        mov dx, di
        mov bx, 10
        xor cx, cx
.div:   push ax                    ; 32-bit / 10: high word first
        mov ax, dx
        xor dx, dx
        div bx
        mov bp, ax                 ; high quotient
        pop ax
        div bx                     ; DX = remainder, AX = low quotient
        push dx
        inc cx
        mov dx, bp
        mov si, ax
        or si, dx
        jnz .div
.out:   pop dx
        add dl, '0'
        mov ah, 2
        int 21h
        loop .out
        mov dx, msg
        mov ah, 9
        int 21h
        ret
msg:    db ' loops/second', 13, 10, '$'
