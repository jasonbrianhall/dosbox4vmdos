; MOUSE.COM: shows the mouse position and buttons from INT 33h, as a game
; sees it, until a key is pressed. nasm -f bin -o MOUSE.COM mouse.asm
        org 100h
        xor ax, ax
        int 33h                    ; reset the driver
        cmp ax, 0FFFFh
        je .loop
        mov dx, nomouse
        mov ah, 9
        int 21h
        ret
.loop:  mov ax, 3
        int 33h                    ; CX = x, DX = y, BX = buttons
        push bx
        push dx
        mov ax, cx
        mov dl, 'X'
        call show
        pop ax
        mov dl, 'Y'
        call show
        pop ax
        mov dl, 'B'
        call show
        mov dl, 13                 ; back to the start of the line
        mov ah, 2
        int 21h
        mov ah, 1
        int 16h                    ; a key: stop
        jz .loop
        xor ah, ah
        int 16h
        mov dx, crlf
        mov ah, 9
        int 21h
        ret

; prints "<DL>=" and AX as 5 digits, then a space
show:   push ax
        mov ah, 2
        int 21h
        mov dl, '='
        int 21h
        pop ax
        mov bx, 10
        mov cx, 5
.d:     xor dx, dx
        div bx
        push dx
        loop .d
        mov cx, 5
.p:     pop dx
        add dl, '0'
        mov ah, 2
        int 21h
        loop .p
        mov dl, ' '
        int 21h
        ret

nomouse: db 'No mouse driver', 13, 10, '$'
crlf:    db 13, 10, '$'
