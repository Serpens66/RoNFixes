.386
.model flat, C
extern rf_member_test_original_handler:DWORD
.code
rf_member_test_handler PROC
    jmp DWORD PTR [rf_member_test_original_handler]
rf_member_test_handler ENDP
.safeseh rf_member_test_handler
END
