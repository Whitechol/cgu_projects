SUMLOOP  START   1000
         LDX     #0            ; X = 0 (索引用)
         LDA     #0            ; A = 0 (總和)
LOOP     ADD     NUMBERS,X     ; A += NUMBERS[X]
         TIX     #5            ; X++，與 5 比較
         JLT     LOOP          ; 如果 X < 5 繼續迴圈
         STA     RESULT        ; 總和存入 RESULT
         +JSUB   PRINT         ; 呼叫輸出子程式 (假設存在)
         RSUB

NUMBERS  WORD    3
         WORD    5
         WORD    7
         WORD    2
         WORD    8
RESULT   RESW    1

PRINT    BYTE    C'...'        ; 假設是輸出子程式位址 placeholder

         END     SUMLOOP