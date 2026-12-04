.686
.model flat, c
.code
prk_add_numbers PROC lhs:DWORD, rhs:DWORD
    mov eax, lhs
    add eax, rhs
    ret
prk_add_numbers ENDP
END
