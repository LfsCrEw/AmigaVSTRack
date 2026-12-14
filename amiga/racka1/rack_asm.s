; rack_asm.s - AmigaVSTRack Fase A1 (06/12/2026)
; Pezzi in assembler: gestore del vettore 20 (livello 4, Arne canali 4..15), server di livello 2, lettura VBR.
; Stessa idea di The Arniex (arniex_asm.s), riscritta per un programma CLI:
; il gestore del vettore e' "da copiare": RackA1 lo copia in un blocco di memoria suo.
; Cosi', se all'uscita qualcuno si e' messo sopra di noi nel vettore, il blocco resta in memoria
; (con il nostro bit a 0 passa tutto avanti) e il programma puo' uscire senza lasciare codice liberato.

        section code,code

        xdef    _stub_inizio
        xdef    _stub_fine
        xdef    _stub_old
        xdef    _stub_eventi
        xdef    _stub_bit
        xdef    _server_asm
        xdef    _leggivbr
        xref    _c_server

; ---- gestore del vettore 20: tutto relativo al PC, si puo' copiare dove si vuole ----
        cnop    0,4
_stub_inizio:
        move.w  d0,-(sp)
        move.w  $dff21e,d0              ; INTREQ2R
        and.w   _stub_bit(pc),d0
        beq.s   .altro
        move.w  _stub_bit(pc),$dff29c   ; INTREQ2: azzera SOLO il nostro bit
        move.l  a0,-(sp)
        lea     _stub_eventi(pc),a0
        addq.l  #1,(a0)                 ; un evento = Arne ha preso il blocco programmato
        move.l  (sp)+,a0
        move.w  #$8008,$dff09c          ; INTREQ: accende PORTS (livello 2), li' lavora il C
        move.w  (sp)+,d0
        rte
.altro: move.w  (sp)+,d0
        move.l  _stub_old(pc),-(sp)     ; non e' nostro: al gestore di prima
        rts
        cnop    0,4
_stub_old:      dc.l    0
_stub_eventi:   dc.l    0
_stub_bit:      dc.w    0
                dc.w    0
_stub_fine:

; ---- server di livello 2 (AddIntServer INTB_PORTS): a1 = is_Data. d0 = 0: la catena continua ----
_server_asm:
        move.l  a1,-(sp)
        jsr     _c_server
        addq.l  #4,sp
        moveq   #0,d0
        rts

; ---- Supervisor(): movec vbr,d0 ; rte ----
_leggivbr:
        dc.w    $4E7A,$0801
        dc.w    $4E73

        end
