
CODE	; 0
;program exit point
	halt 0
dump 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0
dump 0 0 0

CODE	; 8
	proc	; __fatal_ham_error
	break	; c
	;$lcl reason 14
	;$lcl err 10
	;$lcl id c
	break	; 10
	;$lcl func fffffffc
	stack fffffffc
	push.c ffffffff
	;$par
	push.c 114
	;$par
	push.c 8
	sysreq.c 0	; get_func_id
	stack c
	stor.s.pri fffffffc
	;$exp
	break	; 4c
	;$lcl fail fffffff8
	push.c 1
	;$exp
	break	; 58
	load.s.pri fffffffc
	const.alt ffffffff
	jeq c7
	push.c ffffffff
	;$par
	push.s fffffffc
	;$par
	push.c 8
	sysreq.c 1	; callfunc_begin_i
	stack c
	eq.c.pri 1
	jzer c7
	const.pri 1
	jump c8
l.c7
	zero.pri
l.c8
	jzer c6
	;$exp
	break	; c8
	push.s c
	;$par
	push.c 4
	sysreq.c 2	; callfunc_push_int
	stack 8
	;$exp
	break	; ec
	push.s 10
	;$par
	push.c 4
	sysreq.c 2	; callfunc_push_int
	stack 8
	;$exp
	break	; 110
	push.c 0
	;$par
	push.s 14
	;$par
	push.c 8
	sysreq.c 3	; callfunc_push_str
	stack c
	;$exp
	break	; 13c
	push.c 0
	sysreq.c 4	; callfunc_end
	stack 4
	eq.c.pri 1
	jzer c9
	;$exp
	break	; 168
	zero.s fffffff8
	;$exp
l.c9		; 174
l.c6		; 174
	break	; 174
	load.s.pri fffffff8
	jzer ca
	;$exp
	break	; 188
	push.s 14
	;$par
	push.c 4
	sysreq.c 5	; set_fail_state
	stack 8
	;$exp
l.ca		; 1ac
	stack 8
	zero.pri
	retn


DATA	; 45
dump 48 61 6d 46 69 6c 74 65 72 0 

DATA	; 4f
dump 24 ac 134 1bc 244 2cc 354 3dc 464 d0 97 d0 b5 d0 bb d0 
dump b5 d0 bd d1 8b d0 b9 20 28 47 72 65 65 6e 29 0 
dump 0 0 0 0 0 0 0 0 0 0 ff 0 d0 93 d0 be 
dump d0 bb d1 83 d0 b1 d0 be d0 b9 20 28 43 79 61 6e 
dump 29 0 0 0 0 0 0 0 0 0 0 0 0 ff ff d0 
dump 9a d1 80 d0 b0 d1 81 d0 bd d1 8b d0 b9 20 28 52 
dump 65 64 29 0 0 0 0 0 0 0 0 0 0 0 0 ff 
dump 32 32 d0 96 d0 b5 d0 bb d1 82 d1 8b d0 b9 20 28 
dump 59 65 6c 6c 6f 77 29 0 0 0 0 0 0 0 0 0 
dump 0 0 ff ff 0 d0 9b d0 b0 d0 b9 d0 bc 20 28 4c 
dump 69 6d 65 29 0 0 0 0 0 0 0 0 0 0 0 0 
dump 0 0 0 0 0 50 ff 50 d0 91 d0 b5 d0 bb d1 8b 
dump d0 b9 20 28 57 68 69 74 65 29 0 0 0 0 0 0 
dump 0 0 0 0 0 0 0 0 ff ff ff d0 a4 d0 b8 d0 
dump be d0 bb d0 b5 d1 82 d0 be d0 b2 d1 8b d0 b9 20 
dump 28 50 75 72 70 6c 65 29 0 0 0 ff 0 ff d0 9e 
dump d1 80 d0 b0 d0 bd d0 b6 d0 b5 d0 b2 d1 8b d0 b9 
dump 20 28 4f 72 61 6e 67 65 29 0 0 0 0 0 ff 8c 
dump 0 d0 a1 d0 b8 d0 bd d0 b8 d0 b9 20 28 42 6c 75 
dump 65 29 0 0 0 0 0 0 0 0 0 0 0 0 0 0 
dump 0 1e 90 ff 
dump 0 2 4 6 8 a c 10 14 
dump 0 2 4 6 8 a e 12 18 
dump 1 2 3 4 5 6 
dump 0 1 2 3 4 5 
dump 1c 60 a4 e8 12c 170 1b4 33 30 37 32 78 31 39 32 30 
dump 0 0 0 0 0 0 0 c00 780 31 39 32 30 78 31 30 
dump 38 30 0 0 0 0 0 0 0 780 438 32 35 36 30 78 
dump 31 34 34 30 0 0 0 0 0 0 0 a00 5a0 31 36 30 
dump 30 78 39 30 30 0 0 0 0 0 0 0 0 640 384 31 
dump 33 36 36 78 37 36 38 0 0 0 0 0 0 0 0 556 
dump 300 31 32 38 30 78 37 32 30 0 0 0 0 0 0 0 
dump 0 500 2d0 31 30 32 34 78 37 36 38 0 0 0 0 0 
dump 0 0 0 400 300 
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
dump 0
dump 0 
dump ffffffff 

CODE	; 1bc
	proc	; plugin_init
	break	; 1c0
	break	; 1c4
	push.c 10c4
	;$par
	push.c 10c0
	;$par
	push.c 1090
	;$par
	push.c 1080
	;$par
	push.c 1018
	;$par
	push.c 14
	sysreq.c 6	; register_plugin
	stack 18
	;$exp
	break	; 208
	push.c 0
	;$par
	push.c ffffffff
	;$par
	push.c 1138
	;$par
	push.c ffffffff
	;$par
	push.c 1104
	;$par
	push.c 10c8
	;$par
	push.c 18
	sysreq.c 7	; register_clcmd
	stack 1c
	;$exp
	break	; 254
	push.c 0
	;$par
	push.c ffffffff
	;$par
	push.c 1138
	;$par
	push.c ffffffff
	;$par
	push.c 118c
	;$par
	push.c 113c
	;$par
	push.c 18
	sysreq.c 7	; register_clcmd
	stack 1c
	;$exp
	break	; 2a0
	push.c 0
	;$par
	push.c ffffffff
	;$par
	push.c 1138
	;$par
	push.c ffffffff
	;$par
	push.c 11ec
	;$par
	push.c 11c0
	;$par
	push.c 18
	sysreq.c 7	; register_clcmd
	stack 1c
	;$exp
	break	; 2ec
	push.c 0
	;$par
	push.c ffffffff
	;$par
	push.c 1138
	;$par
	push.c ffffffff
	;$par
	push.c 1260
	;$par
	push.c 1220
	;$par
	push.c 18
	sysreq.c 7	; register_clcmd
	stack 1c
	;$exp
	break	; 338
	push.c 0
	;$par
	push.c ffffffff
	;$par
	push.c 1138
	;$par
	push.c ffffffff
	;$par
	push.c 12b4
	;$par
	push.c 1294
	;$par
	push.c 18
	sysreq.c 7	; register_clcmd
	stack 1c
	;$exp
	break	; 384
	push.c 0
	;$par
	push.c ffffffff
	;$par
	push.c 1138
	;$par
	push.c ffffffff
	;$par
	push.c 131c
	;$par
	push.c 12e8
	;$par
	push.c 18
	sysreq.c 7	; register_clcmd
	stack 1c
	;$exp
	break	; 3d0
	push.c 0
	;$par
	push.c ffffffff
	;$par
	push.c 1138
	;$par
	push.c ffffffff
	;$par
	push.c 138c
	;$par
	push.c 1350
	;$par
	push.c 18
	sysreq.c 7	; register_clcmd
	stack 1c
	;$exp
	break	; 41c
	push.c 0
	;$par
	push.c ffffffff
	;$par
	push.c 1138
	;$par
	push.c ffffffff
	;$par
	push.c 13d8
	;$par
	push.c 13c0
	;$par
	push.c 18
	sysreq.c 7	; register_clcmd
	stack 1c
	;$exp
	break	; 468
	push.c 0
	;$par
	push.c ffffffff
	;$par
	push.c 1138
	;$par
	push.c ffffffff
	;$par
	push.c 1444
	;$par
	push.c 140c
	;$par
	push.c 18
	sysreq.c 7	; register_clcmd
	stack 1c
	;$exp
	break	; 4b4
	push.c 14dc
	;$par
	push.c 14d0
	;$par
	push.c 1494
	;$par
	push.c 1470
	;$par
	push.c 10
	sysreq.c 8	; register_event
	stack 14
	;$exp
	break	; 4f0
	push.c 1554
	;$par
	push.c 1548
	;$par
	push.c 1508
	;$par
	push.c 14e0
	;$par
	push.c 10
	sysreq.c 8	; register_event
	stack 14
	;$exp
	break	; 52c
	push.c 14dc
	;$par
	push.c 15c4
	;$par
	push.c 1588
	;$par
	push.c 1564
	;$par
	push.c 10
	sysreq.c 8	; register_event
	stack 14
	;$exp
	break	; 568
	push.c 15e8
	;$par
	push.c 15cc
	;$par
	push.c 4
	sysreq.c 9	; get_user_msgid
	stack 8
	push.pri
	;$par
	push.c 8
	sysreq.c a	; register_message
	stack c
	;$exp
	break	; 5b0
	push.c 1614
	;$par
	push.c 4
	sysreq.c 9	; get_user_msgid
	stack 8
	stor.pri 1010
	;$exp
	break	; 5dc
	push.c 1640
	;$par
	push 1010
	;$par
	push.c 8
	sysreq.c a	; register_message
	stack c
	;$exp
	break	; 608
	push.c 0
	;$par
	push.c 1
	;$par
	push.c 1698
	;$par
	push.c 167c
	;$par
	push.c 0
	;$par
	push.c 14
	sysreq.c b	; RegisterHam
	stack 18
	;$exp
	break	; 64c
	push.c 0
	;$par
	push.c 1
	;$par
	push.c 1704
	;$par
	push.c 16e8
	;$par
	push.c b
	;$par
	push.c 14
	sysreq.c b	; RegisterHam
	stack 18
	;$exp
	break	; 690
	push.c 1758
	;$par
	push.c 4
	sysreq.c c	; nvault_open
	stack 8
	stor.pri 1014
	;$exp
	zero.pri
	retn


DATA	; 406
dump 4d 65 74 61 48 6f 6f 6b 20 43 75 73 74 6f 6d 20 
dump 43 72 6f 73 73 68 61 69 72 0 31 2e 31 0 41 6e 
dump 74 69 67 72 61 76 69 74 79 0 0 0 73 61 79 20 
dump 2f 63 72 6f 73 73 68 61 69 72 0 43 6d 64 5f 4f 
dump 70 65 6e 4d 65 6e 75 0 0 73 61 79 5f 74 65 61 
dump 6d 20 2f 63 72 6f 73 73 68 61 69 72 0 43 6d 64 
dump 5f 4f 70 65 6e 4d 65 6e 75 0 73 61 79 20 2f 78 
dump 68 61 69 72 0 43 6d 64 5f 4f 70 65 6e 4d 65 6e 
dump 75 0 73 61 79 5f 74 65 61 6d 20 2f 78 68 61 69 
dump 72 0 43 6d 64 5f 4f 70 65 6e 4d 65 6e 75 0 73 
dump 61 79 20 2f 63 68 0 43 6d 64 5f 4f 70 65 6e 4d 
dump 65 6e 75 0 73 61 79 5f 74 65 61 6d 20 2f 63 68 
dump 0 43 6d 64 5f 4f 70 65 6e 4d 65 6e 75 0 63 72 
dump 6f 73 73 68 61 69 72 5f 6d 65 6e 75 0 43 6d 64 
dump 5f 4f 70 65 6e 4d 65 6e 75 0 78 68 61 69 72 0 
dump 43 6d 64 5f 4f 70 65 6e 4d 65 6e 75 0 63 72 6f 
dump 73 73 68 61 69 72 5f 72 65 73 0 43 6d 64 5f 53 
dump 65 74 52 65 73 0 52 65 73 65 74 48 55 44 0 45 
dump 76 65 6e 74 5f 52 65 73 65 74 48 55 44 0 62 65 
dump 0 0 43 75 72 57 65 61 70 6f 6e 0 45 76 65 6e 
dump 74 5f 43 75 72 57 65 61 70 6f 6e 0 62 65 0 31 
dump 3d 31 0 44 65 61 74 68 4d 73 67 0 45 76 65 6e 
dump 74 5f 44 65 61 74 68 4d 73 67 0 61 0 53 65 74 
dump 46 4f 56 0 4d 73 67 5f 53 65 74 46 4f 56 0 48 
dump 69 64 65 57 65 61 70 6f 6e 0 4d 73 67 5f 48 69 
dump 64 65 57 65 61 70 6f 6e 0 70 6c 61 79 65 72 0 
dump 66 77 5f 50 6c 61 79 65 72 53 70 61 77 6e 5f 50 
dump 6f 73 74 0 70 6c 61 79 65 72 0 66 77 5f 50 6c 
dump 61 79 65 72 4b 69 6c 6c 65 64 5f 50 6f 73 74 0 
dump 6d 65 74 61 63 72 6f 73 73 68 61 69 72 0 

CODE	; 6c4
	proc	; plugin_end
	break	; 6c8
	break	; 6cc
	load.pri 1014
	const.alt ffffffff
	jeq ed
	;$exp
	break	; 6e8
	push 1014
	;$par
	push.c 4
	sysreq.c d	; nvault_close
	stack 8
	;$exp
	break	; 70c
	const.pri ffffffff
	stor.pri 1014
	;$exp
l.ed		; 720
	zero.pri
	retn

	proc	; client_putinserver
	break	; 72c
	;$lcl id c
	break	; 730
	const.alt f08
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	zero.pri
	stor.i
	;$exp
	break	; 75c
	const.alt f8c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	zero.pri
	stor.i
	;$exp
	break	; 788
	const.alt d7c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	zero.pri
	stor.i
	;$exp
	break	; 7b4
	const.alt e00
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	const.pri 6c4
	move.alt
	load.i
	add
	add.c 40
	load.i
	pop.alt
	stor.i
	;$exp
	break	; 800
	const.alt e84
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	const.pri 6c4
	move.alt
	load.i
	add
	add.c 44
	load.i
	pop.alt
	stor.i
	;$exp
	break	; 84c
	push.s c
	;$par
	push.c 4
	call SetDefaultSettings
	;$exp
	break	; 868
	push.s c
	;$par
	push.c 4
	call LoadSettings
	;$exp
	break	; 884
	push.c 0
	;$par
	push.c 17e8
	;$par
	push.c 0
	;$par
	push.c 17e4
	;$par
	push.s c
	;$par
	push.c 1790
	;$par
	push.c 3f800000
	;$par
	push.c 1c
	sysreq.c e	; set_task
	stack 20
	;$exp
	zero.pri
	retn


DATA	; 5e4
dump 54 61 73 6b 5f 51 75 65 72 79 52 65 73 6f 6c 75 
dump 74 69 6f 6e 0 0 0 

CODE	; 8e0
	proc	; client_disconnected
	break	; 8e4
	;$lcl id c
	break	; 8e8
	push.c 0
	;$par
	push.s c
	;$par
	push.c 8
	sysreq.c f	; remove_task
	stack c
	;$exp
	break	; 914
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz ef
	push.s c
	;$par
	push.c 4
	sysreq.c 11	; is_user_hltv
	stack 8
	jnz ef
	zero.pri
	jump f0
l.ef
	const.pri 1
l.f0
	jzer ee
	;$exp
	break	; 984
	zero.pri
	retn
l.ee		; 990
	break	; 990
	push.s c
	;$par
	push.c 4
	call SaveSettings
	;$exp
	break	; 9ac
	push.s c
	;$par
	push.c 4
	call ClearCrosshair
	;$exp
	break	; 9c8
	const.alt f08
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	zero.pri
	stor.i
	;$exp
	break	; 9f4
	const.alt f8c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	zero.pri
	stor.i
	;$exp
	zero.pri
	retn

	proc	; Task_QueryResolution
	break	; a2c
	;$lcl id c
	break	; a30
	push.s c
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz f2
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz f2
	push.s c
	;$par
	push.c 4
	sysreq.c 11	; is_user_hltv
	stack 8
	jnz f2
	zero.pri
	jump f3
l.f2
	const.pri 1
l.f3
	jzer f1
	;$exp
	break	; acc
	zero.pri
	retn
l.f1		; ad8
	break	; ad8
	push.c 185c
	;$par
	push.c 0
	;$par
	push.c 1828
	;$par
	push.c 17ec
	;$par
	push.s c
	;$par
	push.c 14
	sysreq.c 13	; query_client_cvar
	stack 18
	;$exp
	break	; b1c
	push.c 185c
	;$par
	push.c 0
	;$par
	push.c 18a0
	;$par
	push.c 1860
	;$par
	push.s c
	;$par
	push.c 14
	sysreq.c 13	; query_client_cvar
	stack 18
	;$exp
	zero.pri
	retn


DATA	; 5fb
dump 63 6c 5f 73 63 72 65 65 6e 77 69 64 74 68 0 4f 
dump 6e 51 75 65 72 79 57 69 64 74 68 0 0 63 6c 5f 
dump 73 63 72 65 65 6e 68 65 69 67 68 74 0 4f 6e 51 
dump 75 65 72 79 48 65 69 67 68 74 0 

CODE	; b68
	proc	; OnQueryWidth
	break	; b6c
	;$lcl value 14
	;$lcl cvar 10
	;$lcl id c
	break	; b70
	push.s c
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz f5
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz f5
	push.s c
	;$par
	push.c 4
	sysreq.c 11	; is_user_hltv
	stack 8
	jnz f5
	zero.pri
	jump f6
l.f5
	const.pri 1
l.f6
	jzer f4
	;$exp
	break	; c0c
	zero.pri
	retn
l.f4		; c18
	break	; c18
	;$lcl val fffffffc
	stack fffffffc
	push.s 14
	;$par
	push.c 4
	sysreq.c 14	; str_to_num
	stack 8
	stor.s.pri fffffffc
	;$exp
	break	; c4c
	load.s.pri fffffffc
	move.alt
	zero.pri
	jsgeq f7
	;$exp
	break	; c68
	const.alt e00
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	load.s.pri fffffffc
	stor.i
	;$exp
	break	; c98
	push.s c
	;$par
	push.c 4
	call MatchResolutionPreset
	;$exp
	break	; cb4
	push.s c
	;$par
	push.c 4
	sysreq.c 15	; is_user_alive
	stack 8
	jzer f8
	;$exp
	break	; ce0
	push.s c
	;$par
	push.c 4
	call RedrawCrosshair
	;$exp
l.f8		; cfc
l.f7		; cfc
	stack 4
	zero.pri
	retn

	proc	; OnQueryHeight
	break	; d10
	;$lcl value 14
	;$lcl cvar 10
	;$lcl id c
	break	; d14
	push.s c
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz fa
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz fa
	push.s c
	;$par
	push.c 4
	sysreq.c 11	; is_user_hltv
	stack 8
	jnz fa
	zero.pri
	jump fb
l.fa
	const.pri 1
l.fb
	jzer f9
	;$exp
	break	; db0
	zero.pri
	retn
l.f9		; dbc
	break	; dbc
	;$lcl val fffffffc
	stack fffffffc
	push.s 14
	;$par
	push.c 4
	sysreq.c 14	; str_to_num
	stack 8
	stor.s.pri fffffffc
	;$exp
	break	; df0
	load.s.pri fffffffc
	move.alt
	zero.pri
	jsgeq fc
	;$exp
	break	; e0c
	const.alt e84
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	load.s.pri fffffffc
	stor.i
	;$exp
	break	; e3c
	push.s c
	;$par
	push.c 4
	call MatchResolutionPreset
	;$exp
	break	; e58
	push.s c
	;$par
	push.c 4
	sysreq.c 15	; is_user_alive
	stack 8
	jzer fd
	;$exp
	break	; e84
	push.s c
	;$par
	push.c 4
	call RedrawCrosshair
	;$exp
l.fd		; ea0
l.fc		; ea0
	stack 4
	zero.pri
	retn

	proc	; MatchResolutionPreset
	break	; eb4
	;$lcl id c
	break	; eb8
	;$lcl i fffffffc
	push.c 0
	;$exp
	jump 100
l.fe		; ecc
	break	; ecc
	inc.s fffffffc
	;$exp
l.100
	load.s.pri fffffffc
	const.alt 7
	jsgeq ff
	;$exp
	break	; ef0
	const.alt 6c4
	load.s.pri fffffffc
	bounds 6
	idxaddr
	move.alt
	load.i
	add
	add.c 40
	load.i
	push.pri
	const.alt e00
	load.s.pri c
	bounds 20
	lidx
	pop.alt
	jneq 102
	const.alt 6c4
	load.s.pri fffffffc
	bounds 6
	idxaddr
	move.alt
	load.i
	add
	add.c 44
	load.i
	push.pri
	const.alt e84
	load.s.pri c
	bounds 20
	lidx
	pop.alt
	jneq 102
	const.pri 1
	jump 103
l.102
	zero.pri
l.103
	jzer 101
	;$exp
	break	; fd0
	const.alt d7c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	load.s.pri fffffffc
	stor.i
	;$exp
	break	; 1000
	jump ff
l.101		; 100c
	jump fe
l.ff		; 1014
	stack 4
	zero.pri
	retn

	proc	; SetDefaultSettings
	break	; 1028
	;$lcl id c
	break	; 102c
	const.alt 8d8
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 1
	stor.i
	;$exp
	break	; 105c
	const.alt 95c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 4
	stor.i
	;$exp
	break	; 108c
	const.alt 9e0
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 8
	stor.i
	;$exp
	break	; 10bc
	const.alt a64
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 2
	stor.i
	;$exp
	break	; 10ec
	const.alt ae8
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 2
	stor.i
	;$exp
	break	; 111c
	const.alt b6c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	zero.pri
	stor.i
	;$exp
	break	; 1148
	const.alt bf0
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri ff
	stor.i
	;$exp
	break	; 1178
	const.alt c74
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 1
	stor.i
	;$exp
	break	; 11a8
	const.alt cf8
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 1
	stor.i
	;$exp
	zero.pri
	retn

	proc	; Event_ResetHUD
	break	; 11e4
	;$lcl id c
	break	; 11e8
	push.s c
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz 105
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz 105
	push.s c
	;$par
	push.c 4
	sysreq.c 11	; is_user_hltv
	stack 8
	jnz 105
	zero.pri
	jump 106
l.105
	const.pri 1
l.106
	jzer 104
	;$exp
	break	; 1284
	zero.pri
	retn
l.104		; 1290
	break	; 1290
	push.s c
	;$par
	push.c 4
	sysreq.c 15	; is_user_alive
	stack 8
	jzer 107
	;$exp
	break	; 12bc
	const.alt f08
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	zero.pri
	stor.i
	;$exp
	break	; 12e8
	push.s c
	;$par
	push.c 4
	call UpdateHideWeapon
	;$exp
	break	; 1304
	push.c 0
	;$par
	push.c 17e8
	;$par
	push.c 0
	;$par
	push.c 17e4
	;$par
	push.s c
	;$par
	push.c 18d8
	;$par
	push.c 3dcccccd
	;$par
	push.c 1c
	sysreq.c e	; set_task
	stack 20
	;$exp
l.107		; 1358
	zero.pri
	retn


DATA	; 636
dump 54 61 73 6b 5f 44 65 6c 61 79 65 64 52 65 64 72 
dump 61 77 0 

CODE	; 1360
	proc	; fw_PlayerSpawn_Post
	break	; 1364
	;$lcl id c
	break	; 1368
	push.s c
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz 109
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz 109
	push.s c
	;$par
	push.c 4
	sysreq.c 11	; is_user_hltv
	stack 8
	jnz 109
	zero.pri
	jump 10a
l.109
	const.pri 1
l.10a
	jzer 108
	;$exp
	break	; 1404
	zero.pri
	retn
l.108		; 1410
	break	; 1410
	push.s c
	;$par
	push.c 4
	sysreq.c 15	; is_user_alive
	stack 8
	jzer 10b
	;$exp
	break	; 143c
	const.alt f08
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	zero.pri
	stor.i
	;$exp
	break	; 1468
	push.s c
	;$par
	push.c 4
	call UpdateHideWeapon
	;$exp
	break	; 1484
	push.c 0
	;$par
	push.c 17e8
	;$par
	push.c 0
	;$par
	push.c 17e4
	;$par
	push.s c
	;$par
	push.c 1924
	;$par
	push.c 3dcccccd
	;$par
	push.c 1c
	sysreq.c e	; set_task
	stack 20
	;$exp
l.10b		; 14d8
	zero.pri
	retn


DATA	; 649
dump 54 61 73 6b 5f 44 65 6c 61 79 65 64 52 65 64 72 
dump 61 77 0 

CODE	; 14e0
	proc	; Task_DelayedRedraw
	break	; 14e4
	;$lcl id c
	break	; 14e8
	push.s c
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz 10d
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz 10d
	push.s c
	;$par
	push.c 4
	sysreq.c 11	; is_user_hltv
	stack 8
	jnz 10d
	push.s c
	;$par
	push.c 4
	sysreq.c 15	; is_user_alive
	stack 8
	not
	jnz 10d
	zero.pri
	jump 10e
l.10d
	const.pri 1
l.10e
	jzer 10c
	;$exp
	break	; 15b0
	zero.pri
	retn
l.10c		; 15bc
	break	; 15bc
	push.s c
	;$par
	push.c 4
	call UpdateHideWeapon
	;$exp
	break	; 15d8
	push.s c
	;$par
	push.c 4
	call RedrawCrosshair
	;$exp
	zero.pri
	retn

	proc	; Event_DeathMsg
	break	; 1600
	break	; 1604
	;$lcl victim fffffffc
	stack fffffffc
	push.c 2
	;$par
	push.c 4
	sysreq.c 16	; read_data
	stack 8
	stor.s.pri fffffffc
	;$exp
	break	; 1638
	load.s.pri fffffffc
	const.alt 1
	jsless 110
	load.s.pri fffffffc
	const.alt 20
	jsgrtr 110
	push.s fffffffc
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	jzer 110
	push.s fffffffc
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	not
	jzer 110
	push.s fffffffc
	;$par
	push.c 4
	sysreq.c 11	; is_user_hltv
	stack 8
	not
	jzer 110
	const.pri 1
	jump 111
l.110
	zero.pri
l.111
	jzer 10f
	;$exp
	break	; 1708
	push.c 0
	;$par
	push.s fffffffc
	;$par
	push.c 8
	sysreq.c f	; remove_task
	stack c
	;$exp
	break	; 1734
	push.s fffffffc
	;$par
	push.c 4
	call ClearCrosshair
	;$exp
l.10f		; 1750
	stack 4
	zero.pri
	retn

	proc	; fw_PlayerKilled_Post
	break	; 1764
	;$lcl shouldgib 14
	;$lcl attacker 10
	;$lcl victim c
	break	; 1768
	load.s.pri c
	const.alt 1
	jsless 113
	load.s.pri c
	const.alt 20
	jsgrtr 113
	push.s c
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	jzer 113
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	not
	jzer 113
	push.s c
	;$par
	push.c 4
	sysreq.c 11	; is_user_hltv
	stack 8
	not
	jzer 113
	const.pri 1
	jump 114
l.113
	zero.pri
l.114
	jzer 112
	;$exp
	break	; 1838
	push.c 0
	;$par
	push.s c
	;$par
	push.c 8
	sysreq.c f	; remove_task
	stack c
	;$exp
	break	; 1864
	push.s c
	;$par
	push.c 4
	call ClearCrosshair
	;$exp
l.112		; 1880
	zero.pri
	retn

	proc	; Event_CurWeapon
	break	; 188c
	;$lcl id c
	break	; 1890
	push.s c
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz 116
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz 116
	push.s c
	;$par
	push.c 4
	sysreq.c 15	; is_user_alive
	stack 8
	not
	jnz 116
	zero.pri
	jump 117
l.116
	const.pri 1
l.117
	jzer 115
	;$exp
	break	; 1930
	zero.pri
	retn
l.115		; 193c
	break	; 193c
	;$lcl weaponId fffffffc
	stack fffffffc
	push.c 2
	;$par
	push.c 4
	sysreq.c 16	; read_data
	stack 8
	stor.s.pri fffffffc
	;$exp
	break	; 1970
	;$lcl isSniper fffffff8
	stack fffffffc
	load.s.pri fffffffc
	eq.c.pri 12
	jnz 118
	load.s.pri fffffffc
	eq.c.pri 3
	jnz 118
	load.s.pri fffffffc
	eq.c.pri 18
	jnz 118
	load.s.pri fffffffc
	eq.c.pri d
	jnz 118
	zero.pri
	jump 119
l.118
	const.pri 1
l.119
	stor.s.pri fffffff8
	;$exp
	break	; 19f8
	const.alt f8c
	load.s.pri c
	bounds 20
	lidx
	move.alt
	load.s.pri fffffff8
	jeq 11a
	;$exp
	break	; 1a2c
	const.alt f8c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	load.s.pri fffffff8
	stor.i
	;$exp
	break	; 1a5c
	push.s c
	;$par
	push.c 4
	call RedrawCrosshair
	;$exp
l.11a		; 1a78
	stack 8
	zero.pri
	retn

	proc	; Msg_SetFOV
	break	; 1a8c
	;$lcl id 14
	;$lcl msg_dest 10
	;$lcl msg_id c
	break	; 1a90
	push.s 14
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz 11c
	push.s 14
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz 11c
	push.s 14
	;$par
	push.c 4
	sysreq.c 15	; is_user_alive
	stack 8
	not
	jnz 11c
	zero.pri
	jump 11d
l.11c
	const.pri 1
l.11d
	jzer 11b
	;$exp
	break	; 1b30
	zero.pri
	retn
l.11b		; 1b3c
	break	; 1b3c
	;$lcl fov fffffffc
	stack fffffffc
	push.c 1
	;$par
	push.c 4
	sysreq.c 17	; get_msg_arg_int
	stack 8
	stor.s.pri fffffffc
	;$exp
	break	; 1b70
	;$lcl zoomed fffffff8
	stack fffffffc
	load.s.pri fffffffc
	const.alt 5a
	sless
	stor.s.pri fffffff8
	;$exp
	break	; 1b98
	const.alt f08
	load.s.pri 14
	bounds 20
	lidx
	move.alt
	load.s.pri fffffff8
	jeq 11e
	;$exp
	break	; 1bcc
	const.alt f08
	load.s.pri 14
	bounds 20
	idxaddr
	move.alt
	load.s.pri fffffff8
	stor.i
	;$exp
	break	; 1bfc
	push.s 14
	;$par
	push.c 4
	call RedrawCrosshair
	;$exp
l.11e		; 1c18
	break	; 1c18
	zero.pri
	stack 8
	retn

	proc	; Msg_HideWeapon
	break	; 1c30
	;$lcl id 14
	;$lcl msg_dest 10
	;$lcl msg_id c
	break	; 1c34
	push.s 14
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz 120
	push.s 14
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz 120
	push.s 14
	;$par
	push.c 4
	sysreq.c 11	; is_user_hltv
	stack 8
	jnz 120
	zero.pri
	jump 121
l.120
	const.pri 1
l.121
	jzer 11f
	;$exp
	break	; 1cd0
	zero.pri
	retn
l.11f		; 1cdc
	break	; 1cdc
	const.alt 8d8
	load.s.pri 14
	bounds 20
	lidx
	jzer 122
	;$exp
	break	; 1d04
	;$lcl flags fffffffc
	stack fffffffc
	push.c 1
	;$par
	push.c 4
	sysreq.c 17	; get_msg_arg_int
	stack 8
	stor.s.pri fffffffc
	;$exp
	break	; 1d38
	load.s.pri fffffffc
	const.alt 40
	or
	push.pri
	;$par
	push.c 1
	;$par
	push.c 1
	;$par
	push.c c
	sysreq.c 18	; set_msg_arg_int
	stack 10
	;$exp
	stack 4
l.122		; 1d84
	break	; 1d84
	zero.pri
	retn

	proc	; UpdateHideWeapon
	break	; 1d94
	;$lcl id c
	break	; 1d98
	push.s c
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz 124
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz 124
	push.s c
	;$par
	push.c 4
	sysreq.c 11	; is_user_hltv
	stack 8
	jnz 124
	zero.pri
	jump 125
l.124
	const.pri 1
l.125
	jzer 123
	;$exp
	break	; 1e34
	zero.pri
	retn
l.123		; 1e40
	break	; 1e40
	push.s c
	;$par
	push.c 1970
	;$par
	push 1010
	;$par
	push.c 8
	;$par
	push.c 10
	sysreq.c 19	; message_begin
	stack 14
	;$exp
	break	; 1e7c
	const.alt 8d8
	load.s.pri c
	bounds 20
	lidx
	jzer 126
	const.pri 40
	jump 127
l.126
	zero.pri
l.127
	push.pri
	;$par
	push.c 4
	sysreq.c 1a	; write_byte
	stack 8
	;$exp
	break	; 1ed4
	push.c 0
	sysreq.c 1b	; message_end
	stack 4
	;$exp
	zero.pri
	retn


DATA	; 65c
dump 0 0 0 

CODE	; 1ef8
	proc	; RedrawCrosshair
	break	; 1efc
	;$lcl id c
	break	; 1f00
	push.s c
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz 129
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz 129
	push.s c
	;$par
	push.c 4
	sysreq.c 11	; is_user_hltv
	stack 8
	jnz 129
	zero.pri
	jump 12a
l.129
	const.pri 1
l.12a
	jzer 128
	;$exp
	break	; 1f9c
	zero.pri
	retn
l.128		; 1fa8
	break	; 1fa8
	const.alt 8d8
	load.s.pri c
	bounds 20
	lidx
	not
	jnz 12c
	push.s c
	;$par
	push.c 4
	sysreq.c 15	; is_user_alive
	stack 8
	not
	jnz 12c
	zero.pri
	jump 12d
l.12c
	const.pri 1
l.12d
	jzer 12b
	;$exp
	break	; 201c
	push.s c
	;$par
	push.c 4
	call ClearCrosshair
	;$exp
	break	; 2038
	push.s c
	;$par
	push.c 4
	call UpdateHideWeapon
	;$exp
	break	; 2054
	zero.pri
	retn
l.12b		; 2060
	break	; 2060
	push.s c
	;$par
	push.c 4
	call UpdateHideWeapon
	;$exp
	break	; 207c
	const.alt f08
	load.s.pri c
	bounds 20
	lidx
	jzer 12e
	;$exp
	break	; 20a4
	push.s c
	;$par
	push.c 4
	call ClearCrosshair
	;$exp
	break	; 20c0
	zero.pri
	retn
l.12e		; 20cc
	break	; 20cc
	const.alt f8c
	load.s.pri c
	bounds 20
	lidx
	jzer 130
	const.alt cf8
	load.s.pri c
	bounds 20
	lidx
	not
	jzer 130
	const.pri 1
	jump 131
l.130
	zero.pri
l.131
	jzer 12f
	;$exp
	break	; 2138
	push.s c
	;$par
	push.c 4
	call ClearCrosshair
	;$exp
	break	; 2154
	zero.pri
	retn
l.12f		; 2160
	break	; 2160
	;$lcl sw fffffffc
	stack fffffffc
	const.alt e00
	load.s.pri c
	bounds 20
	lidx
	stor.s.pri fffffffc
	;$exp
	break	; 2190
	;$lcl sh fffffff8
	stack fffffffc
	const.alt e84
	load.s.pri c
	bounds 20
	lidx
	stor.s.pri fffffff8
	;$exp
	break	; 21c0
	load.s.pri fffffffc
	move.alt
	zero.pri
	jsless 132
	;$exp
	break	; 21dc
	const.pri c00
	stor.s.pri fffffffc
	;$exp
l.132		; 21f0
	break	; 21f0
	load.s.pri fffffff8
	move.alt
	zero.pri
	jsless 133
	;$exp
	break	; 220c
	const.pri 780
	stor.s.pri fffffff8
	;$exp
l.133		; 2220
	break	; 2220
	;$lcl fSw fffffff4
	stack fffffffc
	push.s fffffffc
	;$par
	push.c 4
	sysreq.c 1c	; float
	stack 8
	stor.s.pri fffffff4
	;$exp
	break	; 2254
	;$lcl fSh fffffff0
	stack fffffffc
	push.s fffffff8
	;$par
	push.c 4
	sysreq.c 1c	; float
	stack 8
	stor.s.pri fffffff0
	;$exp
	break	; 2288
	;$lcl r ffffffec
	stack fffffffc
	const.pri 13c
	push.pri
	const.alt b6c
	load.s.pri c
	bounds 20
	lidx
	bounds 8
	pop.alt
	idxaddr
	move.alt
	load.i
	add
	add.c 80
	load.i
	stor.s.pri ffffffec
	;$exp
	break	; 22ec
	;$lcl g ffffffe8
	stack fffffffc
	const.pri 13c
	push.pri
	const.alt b6c
	load.s.pri c
	bounds 20
	lidx
	bounds 8
	pop.alt
	idxaddr
	move.alt
	load.i
	add
	add.c 84
	load.i
	stor.s.pri ffffffe8
	;$exp
	break	; 2350
	;$lcl b ffffffe4
	stack fffffffc
	const.pri 13c
	push.pri
	const.alt b6c
	load.s.pri c
	bounds 20
	lidx
	bounds 8
	pop.alt
	idxaddr
	move.alt
	load.i
	add
	add.c 88
	load.i
	stor.s.pri ffffffe4
	;$exp
	break	; 23b4
	;$lcl a ffffffe0
	stack fffffffc
	const.alt bf0
	load.s.pri c
	bounds 20
	lidx
	stor.s.pri ffffffe0
	;$exp
	break	; 23e4
	;$lcl gap ffffffdc
	stack fffffffc
	const.alt 95c
	load.s.pri c
	bounds 20
	lidx
	stor.s.pri ffffffdc
	;$exp
	break	; 2414
	;$lcl len ffffffd8
	stack fffffffc
	const.alt 9e0
	load.s.pri c
	bounds 20
	lidx
	stor.s.pri ffffffd8
	;$exp
	break	; 2444
	;$lcl th ffffffd4
	stack fffffffc
	const.alt a64
	load.s.pri c
	bounds 20
	lidx
	stor.s.pri ffffffd4
	;$exp
	break	; 2474
	;$lcl dot ffffffd0
	stack fffffffc
	const.alt ae8
	load.s.pri c
	bounds 20
	lidx
	stor.s.pri ffffffd0
	;$exp
	break	; 24a4
	;$lcl outline ffffffcc
	stack fffffffc
	const.alt c74
	load.s.pri c
	bounds 20
	lidx
	stor.s.pri ffffffcc
	;$exp
	break	; 24d4
	;$lcl fx ffffffc8
	push.c 0
	;$exp
	;$lcl fy ffffffc4
	push.c 0
	;$exp
	break	; 24e8
	load.s.pri ffffffd0
	move.alt
	zero.pri
	jsgeq 134
	;$exp
	break	; 2504
	load.s.pri ffffffcc
	jzer 135
	;$exp
	break	; 2518
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.s ffffffe0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 1
	;$par
	push.c 1
	;$par
	push.c 42480000
	;$par
	push.c 42480000
	;$par
	load.s.pri ffffffd0
	add.c 2
	push.pri
	;$par
	load.s.pri ffffffd0
	add.c 2
	push.pri
	;$par
	push.c 3b
	;$par
	push.s c
	;$par
	push.c 40
	sysreq.c 1d	; md_drawrectangle
	stack 44
	;$exp
	jump 136
l.135		; 25d4
	break	; 25d4
	push.c 3b
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
l.136		; 2608
	break	; 2608
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.s ffffffe0
	;$par
	push.s ffffffe4
	;$par
	push.s ffffffe8
	;$par
	push.s ffffffec
	;$par
	push.c 1
	;$par
	push.c 1
	;$par
	push.c 42480000
	;$par
	push.c 42480000
	;$par
	push.s ffffffd0
	;$par
	push.s ffffffd0
	;$par
	push.c 32
	;$par
	push.s c
	;$par
	push.c 40
	sysreq.c 1d	; md_drawrectangle
	stack 44
	;$exp
	jump 137
l.134		; 26ac
	break	; 26ac
	push.c 32
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
	break	; 26e0
	push.c 3b
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
l.137		; 2714
	break	; 2714
	load.s.pri ffffffd8
	move.alt
	zero.pri
	jsgeq 138
	;$exp
	break	; 2730
	load.s.pri ffffffcc
	jzer 139
	;$exp
	break	; 2744
	load.s.pri ffffffd8
	load.s.alt ffffffdc
	add
	push.pri
	;$par
	push.c 4
	sysreq.c 1c	; float
	stack 8
	const.alt 3f800000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 1f	; operator+(Float:,Float:)
	stack c
	const.alt 42c80000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 20	; operator*(Float:,Float:)
	stack c
	move.alt
	load.s.pri fffffff0
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 21	; operator/(Float:,Float:)
	stack c
	const.alt 42480000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 22	; operator-(Float:,Float:)
	stack c
	stor.s.pri ffffffc4
	;$exp
	break	; 2824
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.s ffffffe0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 1
	;$par
	push.s ffffffc4
	;$par
	push.c 42480000
	;$par
	load.s.pri ffffffd8
	add.c 2
	push.pri
	;$par
	load.s.pri ffffffd4
	add.c 2
	push.pri
	;$par
	push.c 37
	;$par
	push.s c
	;$par
	push.c 40
	sysreq.c 1d	; md_drawrectangle
	stack 44
	;$exp
	jump 13a
l.139		; 28e0
	break	; 28e0
	push.c 37
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
l.13a		; 2914
	break	; 2914
	load.s.pri ffffffd8
	load.s.alt ffffffdc
	add
	push.pri
	;$par
	push.c 4
	sysreq.c 1c	; float
	stack 8
	const.alt 42c80000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 20	; operator*(Float:,Float:)
	stack c
	move.alt
	load.s.pri fffffff0
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 21	; operator/(Float:,Float:)
	stack c
	const.alt 42480000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 22	; operator-(Float:,Float:)
	stack c
	stor.s.pri ffffffc4
	;$exp
	break	; 29cc
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.s ffffffe0
	;$par
	push.s ffffffe4
	;$par
	push.s ffffffe8
	;$par
	push.s ffffffec
	;$par
	push.c 0
	;$par
	push.c 1
	;$par
	push.s ffffffc4
	;$par
	push.c 42480000
	;$par
	push.s ffffffd8
	;$par
	push.s ffffffd4
	;$par
	push.c 33
	;$par
	push.s c
	;$par
	push.c 40
	sysreq.c 1d	; md_drawrectangle
	stack 44
	;$exp
	break	; 2a68
	load.s.pri ffffffcc
	jzer 13b
	;$exp
	break	; 2a7c
	push.s ffffffdc
	;$par
	push.c 4
	sysreq.c 1c	; float
	stack 8
	move.alt
	const.pri 3f800000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 22	; operator-(Float:,Float:)
	stack c
	const.alt 42c80000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 20	; operator*(Float:,Float:)
	stack c
	move.alt
	load.s.pri fffffff0
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 21	; operator/(Float:,Float:)
	stack c
	const.alt 42480000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 1f	; operator+(Float:,Float:)
	stack c
	stor.s.pri ffffffc4
	;$exp
	break	; 2b50
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.s ffffffe0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 1
	;$par
	push.s ffffffc4
	;$par
	push.c 42480000
	;$par
	load.s.pri ffffffd8
	add.c 2
	push.pri
	;$par
	load.s.pri ffffffd4
	add.c 2
	push.pri
	;$par
	push.c 38
	;$par
	push.s c
	;$par
	push.c 40
	sysreq.c 1d	; md_drawrectangle
	stack 44
	;$exp
	jump 13c
l.13b		; 2c0c
	break	; 2c0c
	push.c 38
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
l.13c		; 2c40
	break	; 2c40
	push.s ffffffdc
	;$par
	push.c 4
	sysreq.c 1c	; float
	stack 8
	const.alt 42c80000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 20	; operator*(Float:,Float:)
	stack c
	move.alt
	load.s.pri fffffff0
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 21	; operator/(Float:,Float:)
	stack c
	const.alt 42480000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 1f	; operator+(Float:,Float:)
	stack c
	stor.s.pri ffffffc4
	;$exp
	break	; 2ce8
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.s ffffffe0
	;$par
	push.s ffffffe4
	;$par
	push.s ffffffe8
	;$par
	push.s ffffffec
	;$par
	push.c 0
	;$par
	push.c 1
	;$par
	push.s ffffffc4
	;$par
	push.c 42480000
	;$par
	push.s ffffffd8
	;$par
	push.s ffffffd4
	;$par
	push.c 34
	;$par
	push.s c
	;$par
	push.c 40
	sysreq.c 1d	; md_drawrectangle
	stack 44
	;$exp
	break	; 2d84
	load.s.pri ffffffcc
	jzer 13d
	;$exp
	break	; 2d98
	load.s.pri ffffffd8
	load.s.alt ffffffdc
	add
	push.pri
	;$par
	push.c 4
	sysreq.c 1c	; float
	stack 8
	const.alt 3f800000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 1f	; operator+(Float:,Float:)
	stack c
	const.alt 42c80000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 20	; operator*(Float:,Float:)
	stack c
	move.alt
	load.s.pri fffffff4
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 21	; operator/(Float:,Float:)
	stack c
	const.alt 42480000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 22	; operator-(Float:,Float:)
	stack c
	stor.s.pri ffffffc8
	;$exp
	break	; 2e78
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.s ffffffe0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 1
	;$par
	push.c 0
	;$par
	push.c 42480000
	;$par
	push.s ffffffc8
	;$par
	load.s.pri ffffffd4
	add.c 2
	push.pri
	;$par
	load.s.pri ffffffd8
	add.c 2
	push.pri
	;$par
	push.c 39
	;$par
	push.s c
	;$par
	push.c 40
	sysreq.c 1d	; md_drawrectangle
	stack 44
	;$exp
	jump 13e
l.13d		; 2f34
	break	; 2f34
	push.c 39
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
l.13e		; 2f68
	break	; 2f68
	load.s.pri ffffffd8
	load.s.alt ffffffdc
	add
	push.pri
	;$par
	push.c 4
	sysreq.c 1c	; float
	stack 8
	const.alt 42c80000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 20	; operator*(Float:,Float:)
	stack c
	move.alt
	load.s.pri fffffff4
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 21	; operator/(Float:,Float:)
	stack c
	const.alt 42480000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 22	; operator-(Float:,Float:)
	stack c
	stor.s.pri ffffffc8
	;$exp
	break	; 3020
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.s ffffffe0
	;$par
	push.s ffffffe4
	;$par
	push.s ffffffe8
	;$par
	push.s ffffffec
	;$par
	push.c 1
	;$par
	push.c 0
	;$par
	push.c 42480000
	;$par
	push.s ffffffc8
	;$par
	push.s ffffffd4
	;$par
	push.s ffffffd8
	;$par
	push.c 35
	;$par
	push.s c
	;$par
	push.c 40
	sysreq.c 1d	; md_drawrectangle
	stack 44
	;$exp
	break	; 30bc
	load.s.pri ffffffcc
	jzer 13f
	;$exp
	break	; 30d0
	push.s ffffffdc
	;$par
	push.c 4
	sysreq.c 1c	; float
	stack 8
	move.alt
	const.pri 3f800000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 22	; operator-(Float:,Float:)
	stack c
	const.alt 42c80000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 20	; operator*(Float:,Float:)
	stack c
	move.alt
	load.s.pri fffffff4
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 21	; operator/(Float:,Float:)
	stack c
	const.alt 42480000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 1f	; operator+(Float:,Float:)
	stack c
	stor.s.pri ffffffc8
	;$exp
	break	; 31a4
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.s ffffffe0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 1
	;$par
	push.c 0
	;$par
	push.c 42480000
	;$par
	push.s ffffffc8
	;$par
	load.s.pri ffffffd4
	add.c 2
	push.pri
	;$par
	load.s.pri ffffffd8
	add.c 2
	push.pri
	;$par
	push.c 3a
	;$par
	push.s c
	;$par
	push.c 40
	sysreq.c 1d	; md_drawrectangle
	stack 44
	;$exp
	jump 140
l.13f		; 3260
	break	; 3260
	push.c 3a
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
l.140		; 3294
	break	; 3294
	push.s ffffffdc
	;$par
	push.c 4
	sysreq.c 1c	; float
	stack 8
	const.alt 42c80000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 20	; operator*(Float:,Float:)
	stack c
	move.alt
	load.s.pri fffffff4
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 21	; operator/(Float:,Float:)
	stack c
	const.alt 42480000
	push.pri
	push.alt
	;$par
	push.c 8
	sysreq.c 1f	; operator+(Float:,Float:)
	stack c
	stor.s.pri ffffffc8
	;$exp
	break	; 333c
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.c 0
	;$par
	push.s ffffffe0
	;$par
	push.s ffffffe4
	;$par
	push.s ffffffe8
	;$par
	push.s ffffffec
	;$par
	push.c 1
	;$par
	push.c 0
	;$par
	push.c 42480000
	;$par
	push.s ffffffc8
	;$par
	push.s ffffffd4
	;$par
	push.s ffffffd8
	;$par
	push.c 36
	;$par
	push.s c
	;$par
	push.c 40
	sysreq.c 1d	; md_drawrectangle
	stack 44
	;$exp
	jump 141
l.138		; 33e0
	break	; 33e0
	push.c 33
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
	break	; 3414
	push.c 34
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
	break	; 3448
	push.c 35
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
	break	; 347c
	push.c 36
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
	break	; 34b0
	push.c 37
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
	break	; 34e4
	push.c 38
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
	break	; 3518
	push.c 39
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
	break	; 354c
	push.c 3a
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
l.141		; 3580
	stack 3c
	zero.pri
	retn

	proc	; ClearCrosshair
	break	; 3594
	;$lcl id c
	break	; 3598
	push.s c
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz 143
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz 143
	push.s c
	;$par
	push.c 4
	sysreq.c 11	; is_user_hltv
	stack 8
	jnz 143
	zero.pri
	jump 144
l.143
	const.pri 1
l.144
	jzer 142
	;$exp
	break	; 3634
	zero.pri
	retn
l.142		; 3640
	break	; 3640
	push.c 32
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
	break	; 3674
	push.c 33
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
	break	; 36a8
	push.c 34
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
	break	; 36dc
	push.c 35
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
	break	; 3710
	push.c 36
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
	break	; 3744
	push.c 37
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
	break	; 3778
	push.c 38
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
	break	; 37ac
	push.c 39
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
	break	; 37e0
	push.c 3a
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
	break	; 3814
	push.c 3b
	;$par
	push.c 4
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 1e	; md_removedrawing
	stack 10
	;$exp
	zero.pri
	retn

	proc	; Cmd_OpenMenu
	break	; 3854
	;$lcl id c
	break	; 3858
	push.s c
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz 146
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz 146
	zero.pri
	jump 147
l.146
	const.pri 1
l.147
	jzer 145
	;$exp
	break	; 38cc
	const.pri 1
	retn
l.145		; 38dc
	break	; 38dc
	push.s c
	;$par
	push.c 4
	call ShowCrosshairMenu
	;$exp
	break	; 38f8
	const.pri 1
	retn

	proc	; Cmd_SetRes
	break	; 390c
	;$lcl id c
	break	; 3910
	push.s c
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz 149
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz 149
	zero.pri
	jump 14a
l.149
	const.pri 1
l.14a
	jzer 148
	;$exp
	break	; 3984
	const.pri 1
	retn
l.148		; 3994
	break	; 3994
	;$lcl sW ffffffe0
	stack ffffffe0
	zero.pri
	addr.alt ffffffe0
	fill 20
	;$lcl sH ffffffc0
	stack ffffffe0
	zero.pri
	addr.alt ffffffc0
	fill 20
	break	; 39d0
	push.c 7
	;$par
	pushaddr ffffffe0
	;$par
	push.c 1
	;$par
	push.c c
	sysreq.c 23	; read_argv
	stack 10
	;$exp
	break	; 3a04
	push.c 7
	;$par
	pushaddr ffffffc0
	;$par
	push.c 2
	;$par
	push.c c
	sysreq.c 23	; read_argv
	stack 10
	;$exp
	break	; 3a38
	;$lcl w ffffffbc
	stack fffffffc
	pushaddr ffffffe0
	;$par
	push.c 4
	sysreq.c 14	; str_to_num
	stack 8
	stor.s.pri ffffffbc
	;$exp
	break	; 3a6c
	;$lcl h ffffffb8
	stack fffffffc
	pushaddr ffffffc0
	;$par
	push.c 4
	sysreq.c 14	; str_to_num
	stack 8
	stor.s.pri ffffffb8
	;$exp
	break	; 3aa0
	load.s.pri ffffffbc
	move.alt
	zero.pri
	xchg
	jsleq 14c
	load.s.pri ffffffb8
	move.alt
	zero.pri
	xchg
	jsleq 14c
	const.pri 1
	jump 14d
l.14c
	zero.pri
l.14d
	jzer 14b
	;$exp
	break	; 3af8
	const.alt e00
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	load.s.pri ffffffbc
	stor.i
	;$exp
	break	; 3b28
	const.alt e84
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	load.s.pri ffffffb8
	stor.i
	;$exp
	break	; 3b58
	push.s c
	;$par
	push.c 4
	call MatchResolutionPreset
	;$exp
	break	; 3b74
	pushaddr ffffffb8
	;$par
	pushaddr ffffffbc
	;$par
	push.c 197c
	;$par
	push.c 3
	;$par
	push.s c
	;$par
	push.c 14
	sysreq.c 24	; client_print
	stack 18
	;$exp
	break	; 3bb8
	push.s c
	;$par
	push.c 4
	sysreq.c 15	; is_user_alive
	stack 8
	jzer 14e
	;$exp
	break	; 3be4
	push.s c
	;$par
	push.c 4
	call RedrawCrosshair
	;$exp
l.14e		; 3c00
	jump 14f
l.14b		; 3c08
	break	; 3c08
	push.c 1a90
	;$par
	push.c 3
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 24	; client_print
	stack 10
	;$exp
l.14f		; 3c3c
	break	; 3c3c
	const.pri 1
	stack 48
	retn


DATA	; 65f
dump 5b 4d 65 74 61 43 72 6f 73 73 68 61 69 72 5d 20 
dump d0 a0 d0 b0 d0 b7 d1 80 d0 b5 d1 88 d0 b5 d0 bd 
dump d0 b8 d0 b5 20 d1 83 d1 81 d1 82 d0 b0 d0 bd d0 
dump be d0 b2 d0 bb d0 b5 d0 bd d0 be 3a 20 25 64 20 
dump 78 20 25 64 0 5b 4d 65 74 61 43 72 6f 73 73 68 
dump 61 69 72 5d 20 d0 98 d1 81 d0 bf d0 be d0 bb d1 
dump 8c d0 b7 d0 be d0 b2 d0 b0 d0 bd d0 b8 d0 b5 3a 
dump 20 63 72 6f 73 73 68 61 69 72 5f 72 65 73 20 3c 
dump d1 88 d0 b8 d1 80 d0 b8 d0 bd d0 b0 3e 20 3c d0 
dump b2 d1 8b d1 81 d0 be d1 82 d0 b0 3e 20 28 d0 bd 
dump d0 b0 d0 bf d1 80 d0 b8 d0 bc d0 b5 d1 80 3a 20 
dump 63 72 6f 73 73 68 61 69 72 5f 72 65 73 20 33 30 
dump 37 32 20 31 39 32 30 29 0 

CODE	; 3c54
	proc	; ShowCrosshairMenu
	break	; 3c58
	;$lcl id c
	break	; 3c5c
	;$lcl title fffffe00
	stack fffffe00
	zero.pri
	addr.alt fffffe00
	fill 200
	break	; 3c7c
	const.alt e84
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	;$par
	const.alt e00
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	;$par
	push.c 1ca0
	;$par
	push.c 7f
	;$par
	pushaddr fffffe00
	;$par
	push.c 14
	sysreq.c 25	; formatex
	stack 18
	;$exp
	break	; 3cf0
	;$lcl menu fffffdfc
	stack fffffffc
	push.c 0
	;$par
	push.c 1df8
	;$par
	pushaddr fffffe00
	;$par
	push.c c
	sysreq.c 26	; menu_create
	stack 10
	stor.s.pri fffffdfc
	;$exp
	break	; 3d34
	;$lcl item fffffbfc
	stack fffffe00
	zero.pri
	addr.alt fffffbfc
	fill 200
	break	; 3d54
	const.alt 8d8
	load.s.pri c
	bounds 20
	lidx
	jzer 150
	const.pri 1e80
	jump 151
l.150
	const.pri 1ecc
l.151
	push.pri
	;$par
	push.c 1e3c
	;$par
	push.c 7f
	;$par
	pushaddr fffffbfc
	;$par
	push.c 10
	sysreq.c 25	; formatex
	stack 14
	;$exp
	break	; 3dc8
	push.c ffffffff
	;$par
	push.c 0
	;$par
	push.c 1f20
	;$par
	pushaddr fffffbfc
	;$par
	push.s fffffdfc
	;$par
	push.c 14
	sysreq.c 27	; menu_additem
	stack 18
	;$exp
	break	; 3e0c
	const.alt 95c
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	;$par
	push.c 1f28
	;$par
	push.c 7f
	;$par
	pushaddr fffffbfc
	;$par
	push.c 10
	sysreq.c 25	; formatex
	stack 14
	;$exp
	break	; 3e60
	push.c ffffffff
	;$par
	push.c 0
	;$par
	push.c 1fd0
	;$par
	pushaddr fffffbfc
	;$par
	push.s fffffdfc
	;$par
	push.c 14
	sysreq.c 27	; menu_additem
	stack 18
	;$exp
	break	; 3ea4
	const.alt 9e0
	load.s.pri c
	bounds 20
	lidx
	jnz 152
	;$exp
	break	; 3ecc
	push.c 1fd8
	;$par
	push.c 7f
	;$par
	pushaddr fffffbfc
	;$par
	push.c c
	sysreq.c 25	; formatex
	stack 10
	;$exp
	jump 153
l.152		; 3f08
	break	; 3f08
	const.alt 9e0
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	;$par
	push.c 20e4
	;$par
	push.c 7f
	;$par
	pushaddr fffffbfc
	;$par
	push.c 10
	sysreq.c 25	; formatex
	stack 14
	;$exp
l.153		; 3f5c
	break	; 3f5c
	push.c ffffffff
	;$par
	push.c 0
	;$par
	push.c 2184
	;$par
	pushaddr fffffbfc
	;$par
	push.s fffffdfc
	;$par
	push.c 14
	sysreq.c 27	; menu_additem
	stack 18
	;$exp
	break	; 3fa0
	const.alt a64
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	;$par
	push.c 218c
	;$par
	push.c 7f
	;$par
	pushaddr fffffbfc
	;$par
	push.c 10
	sysreq.c 25	; formatex
	stack 14
	;$exp
	break	; 3ff4
	push.c ffffffff
	;$par
	push.c 0
	;$par
	push.c 2248
	;$par
	pushaddr fffffbfc
	;$par
	push.s fffffdfc
	;$par
	push.c 14
	sysreq.c 27	; menu_additem
	stack 18
	;$exp
	break	; 4038
	const.alt ae8
	load.s.pri c
	bounds 20
	lidx
	jnz 154
	;$exp
	break	; 4060
	push.c 2250
	;$par
	push.c 7f
	;$par
	pushaddr fffffbfc
	;$par
	push.c c
	sysreq.c 25	; formatex
	stack 10
	;$exp
	jump 155
l.154		; 409c
	break	; 409c
	const.alt ae8
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	;$par
	push.c 2328
	;$par
	push.c 7f
	;$par
	pushaddr fffffbfc
	;$par
	push.c 10
	sysreq.c 25	; formatex
	stack 14
	;$exp
l.155		; 40f0
	break	; 40f0
	push.c ffffffff
	;$par
	push.c 0
	;$par
	push.c 23ec
	;$par
	pushaddr fffffbfc
	;$par
	push.s fffffdfc
	;$par
	push.c 14
	sysreq.c 27	; menu_additem
	stack 18
	;$exp
	break	; 4134
	const.pri 13c
	push.pri
	const.alt b6c
	load.s.pri c
	bounds 20
	lidx
	bounds 8
	pop.alt
	idxaddr
	move.alt
	load.i
	add
	push.pri
	;$par
	push.c 23f4
	;$par
	push.c 7f
	;$par
	pushaddr fffffbfc
	;$par
	push.c 10
	sysreq.c 25	; formatex
	stack 14
	;$exp
	break	; 41b0
	push.c ffffffff
	;$par
	push.c 0
	;$par
	push.c 247c
	;$par
	pushaddr fffffbfc
	;$par
	push.s fffffdfc
	;$par
	push.c 14
	sysreq.c 27	; menu_additem
	stack 18
	;$exp
	break	; 41f4
	const.alt c74
	load.s.pri c
	bounds 20
	lidx
	jzer 156
	const.pri 252c
	jump 157
l.156
	const.pri 25a4
l.157
	push.pri
	;$par
	push.c 2484
	;$par
	push.c 7f
	;$par
	pushaddr fffffbfc
	;$par
	push.c 10
	sysreq.c 25	; formatex
	stack 14
	;$exp
	break	; 4268
	push.c ffffffff
	;$par
	push.c 0
	;$par
	push.c 25d8
	;$par
	pushaddr fffffbfc
	;$par
	push.s fffffdfc
	;$par
	push.c 14
	sysreq.c 27	; menu_additem
	stack 18
	;$exp
	break	; 42ac
	const.pri 6c4
	push.pri
	const.alt d7c
	load.s.pri c
	bounds 20
	lidx
	bounds 6
	pop.alt
	idxaddr
	move.alt
	load.i
	add
	push.pri
	;$par
	push.c 25e0
	;$par
	push.c 7f
	;$par
	pushaddr fffffbfc
	;$par
	push.c 10
	sysreq.c 25	; formatex
	stack 14
	;$exp
	break	; 4328
	push.c ffffffff
	;$par
	push.c 0
	;$par
	push.c 2704
	;$par
	pushaddr fffffbfc
	;$par
	push.s fffffdfc
	;$par
	push.c 14
	sysreq.c 27	; menu_additem
	stack 18
	;$exp
	break	; 436c
	push.c ffffffff
	;$par
	push.c 0
	;$par
	push.c 27fc
	;$par
	push.c 270c
	;$par
	push.s fffffdfc
	;$par
	push.c 14
	sysreq.c 27	; menu_additem
	stack 18
	;$exp
	break	; 43b0
	const.pri 1
	heap 4
	stor.i
	push.alt
	;$par
	push.c 6
	;$par
	push.s fffffdfc
	;$par
	push.c c
	sysreq.c 28	; menu_setprop
	stack 10
	heap fffffffc
	;$exp
	break	; 43fc
	push.c ffffffff
	;$par
	push.c 0
	;$par
	push.s fffffdfc
	;$par
	push.s c
	;$par
	push.c 10
	sysreq.c 29	; menu_display
	stack 14
	;$exp
	stack 404
	zero.pri
	retn


DATA	; 728
dump 5c 79 5b 4d 65 74 61 43 72 6f 73 73 68 61 69 72 
dump 5d 20 5c 77 d0 9d d0 b0 d1 81 d1 82 d1 80 d0 be 
dump d0 b9 d0 ba d0 b8 20 d0 bf d1 80 d0 b8 d1 86 d0 
dump b5 d0 bb d0 b0 a 5c 64 d0 a0 d0 b0 d0 b7 d1 80 
dump d0 b5 d1 88 d0 b5 d0 bd d0 b8 d0 b5 3a 20 25 64 
dump 20 78 20 25 64 0 4d 65 6e 75 48 61 6e 64 6c 65 
dump 72 5f 4d 61 69 6e 0 d0 9f d1 80 d0 b8 d1 86 d0 
dump b5 d0 bb 3a 20 25 73 0 5c 79 5b d0 92 d0 9a d0 
dump 9b d0 ae d0 a7 d0 95 d0 9d 5d 0 5c 72 5b d0 92 
dump d0 ab d0 9a d0 9b d0 ae d0 a7 d0 95 d0 9d 5d 0 
dump 31 0 d0 97 d0 b0 d0 b7 d0 be d1 80 20 d0 b2 20 
dump d1 86 d0 b5 d0 bd d1 82 d1 80 d0 b5 20 28 47 61 
dump 70 29 3a 20 5c 79 25 64 20 70 78 0 32 0 d0 94 
dump d0 bb d0 b8 d0 bd d0 b0 20 d0 bb d0 b8 d0 bd d0 
dump b8 d0 b9 20 28 4c 65 6e 67 74 68 29 3a 20 5c 72 
dump 30 20 70 78 20 5c 64 28 d0 a2 d0 be d0 bb d1 8c 
dump d0 ba d0 be 20 d1 82 d0 be d1 87 d0 ba d0 b0 29 
dump 0 d0 94 d0 bb d0 b8 d0 bd d0 b0 20 d0 bb d0 b8 
dump d0 bd d0 b8 d0 b9 20 28 4c 65 6e 67 74 68 29 3a 
dump 20 5c 79 25 64 20 70 78 0 33 0 d0 a2 d0 be d0 
dump bb d1 89 d0 b8 d0 bd d0 b0 20 d0 bb d0 b8 d0 bd 
dump d0 b8 d0 b9 20 28 54 68 69 63 6b 6e 65 73 73 29 
dump 3a 20 5c 79 25 64 20 70 78 0 34 0 d0 a6 d0 b5 
dump d0 bd d1 82 d1 80 d0 b0 d0 bb d1 8c d0 bd d0 b0 
dump d1 8f 20 d1 82 d0 be d1 87 d0 ba d0 b0 20 28 44 
dump 6f 74 29 3a 20 5c 64 5b d0 92 d1 8b d0 ba d0 bb 
dump 5d 0 d0 a6 d0 b5 d0 bd d1 82 d1 80 d0 b0 d0 bb 
dump d1 8c d0 bd d0 b0 d1 8f 20 d1 82 d0 be d1 87 d0 
dump ba d0 b0 20 28 44 6f 74 29 3a 20 5c 79 25 64 20 
dump 70 78 0 35 0 d0 a6 d0 b2 d0 b5 d1 82 20 d0 bf 
dump d1 80 d0 b8 d1 86 d0 b5 d0 bb d0 b0 3a 20 5c 79 
dump 25 73 20 5c 77 3e 0 36 0 d0 9a d0 be d0 bd d1 
dump 82 d1 80 d0 b0 d1 81 d1 82 d0 bd d0 b0 d1 8f 20 
dump d0 be d0 b1 d0 b2 d0 be d0 b4 d0 ba d0 b0 3a 20 
dump 25 73 0 5c 79 5b d0 92 d0 ba d0 bb 20 2d 20 31 
dump 70 78 20 d1 87 d0 b5 d1 80 d0 bd d0 b0 d1 8f 5d 
dump 0 5c 64 5b d0 92 d1 8b d0 ba d0 bb 5d 0 37 0 
dump d0 a0 d0 b0 d0 b7 d1 80 d0 b5 d1 88 d0 b5 d0 bd 
dump d0 b8 d0 b5 20 d1 8d d0 ba d1 80 d0 b0 d0 bd d0 
dump b0 3a 20 5c 79 5b 25 73 5d 20 5c 64 28 d0 ba d0 
dump bb d0 b8 d0 ba 20 d0 b4 d0 bb d1 8f 20 d1 81 d0 
dump bc d0 b5 d0 bd d1 8b 29 0 38 0 5c 77 d0 93 d0 
dump be d1 82 d0 be d0 b2 d1 8b d0 b5 20 d0 bf d1 80 
dump d0 b5 d1 81 d0 b5 d1 82 d1 8b 20 28 43 53 3a 47 
dump 4f 2c 20 56 61 6c 6f 72 61 6e 74 2c 20 65 74 63 
dump 2e 29 20 5c 79 3e 0 39 0 

CODE	; 4448
	proc	; MenuHandler_Main
	break	; 444c
	;$lcl item 14
	;$lcl menu 10
	;$lcl id c
	break	; 4450
	load.s.pri 14
	eq.c.pri fffffffd
	jnz 159
	push.s c
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz 159
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz 159
	zero.pri
	jump 15a
l.159
	const.pri 1
l.15a
	jzer 158
	;$exp
	break	; 44dc
	push.s 10
	;$par
	push.c 4
	sysreq.c 2a	; menu_destroy
	stack 8
	;$exp
	break	; 4500
	const.pri 1
	retn
l.158		; 4510
	break	; 4510
	;$lcl data ffffffe8
	stack ffffffe8
	zero.pri
	addr.alt ffffffe8
	fill 18
	;$lcl name fffffee8
	stack ffffff00
	zero.pri
	addr.alt fffffee8
	fill 100
	;$lcl access fffffee4
	push.c 0
	;$exp
	;$lcl callback fffffee0
	push.c 0
	;$exp
	break	; 455c
	pushaddr fffffee0
	;$par
	push.c 3f
	;$par
	pushaddr fffffee8
	;$par
	push.c 5
	;$par
	pushaddr ffffffe8
	;$par
	pushaddr fffffee4
	;$par
	push.s 14
	;$par
	push.s 10
	;$par
	push.c 20
	sysreq.c 2b	; menu_item_getinfo
	stack 24
	;$exp
	break	; 45b8
	;$lcl key fffffedc
	stack fffffffc
	pushaddr ffffffe8
	;$par
	push.c 4
	sysreq.c 14	; str_to_num
	stack 8
	stor.s.pri fffffedc
	;$exp
	break	; 45ec
	push.s 10
	;$par
	push.c 4
	sysreq.c 2a	; menu_destroy
	stack 8
	;$exp
	break	; 4610
	load.s.pri fffffedc
	switch 15b
l.15d		; 4624
	break	; 4624
	const.alt 8d8
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	const.alt 8d8
	load.s.pri c
	bounds 20
	lidx
	not
	pop.alt
	stor.i
	;$exp
	jump 15c
l.15e		; 4678
	break	; 4678
	;$lcl curIdx fffffed8
	push.c 0
	;$exp
	break	; 4684
	;$lcl i fffffed4
	push.c 0
	;$exp
	jump 161
l.15f		; 4698
	break	; 4698
	inc.s fffffed4
	;$exp
l.161
	load.s.pri fffffed4
	const.alt 9
	jsgeq 160
	;$exp
	break	; 46bc
	const.alt 64c
	load.s.pri fffffed4
	bounds 8
	lidx
	push.pri
	const.alt 95c
	load.s.pri c
	bounds 20
	lidx
	pop.alt
	jneq 162
	;$exp
	break	; 4708
	load.s.pri fffffed4
	stor.s.pri fffffed8
	;$exp
	break	; 471c
	jump 160
l.162		; 4728
	jump 15f
l.160		; 4730
	stack 4
	break	; 4738
	load.s.pri fffffed8
	add.c 1
	move.alt
	const.pri 9
	sdiv.alt
	move.pri
	stor.s.pri fffffed8
	;$exp
	break	; 4768
	const.alt 95c
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	const.alt 64c
	load.s.pri fffffed8
	bounds 8
	lidx
	pop.alt
	stor.i
	;$exp
	stack 4
	jump 15c
l.163		; 47c0
	break	; 47c0
	;$lcl curIdx fffffed8
	push.c 0
	;$exp
	break	; 47cc
	;$lcl i fffffed4
	push.c 0
	;$exp
	jump 166
l.164		; 47e0
	break	; 47e0
	inc.s fffffed4
	;$exp
l.166
	load.s.pri fffffed4
	const.alt 9
	jsgeq 165
	;$exp
	break	; 4804
	const.alt 670
	load.s.pri fffffed4
	bounds 8
	lidx
	push.pri
	const.alt 9e0
	load.s.pri c
	bounds 20
	lidx
	pop.alt
	jneq 167
	;$exp
	break	; 4850
	load.s.pri fffffed4
	stor.s.pri fffffed8
	;$exp
	break	; 4864
	jump 165
l.167		; 4870
	jump 164
l.165		; 4878
	stack 4
	break	; 4880
	load.s.pri fffffed8
	add.c 1
	move.alt
	const.pri 9
	sdiv.alt
	move.pri
	stor.s.pri fffffed8
	;$exp
	break	; 48b0
	const.alt 9e0
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	const.alt 670
	load.s.pri fffffed8
	bounds 8
	lidx
	pop.alt
	stor.i
	;$exp
	break	; 48f8
	const.alt 9e0
	load.s.pri c
	bounds 20
	lidx
	jnz 169
	const.alt ae8
	load.s.pri c
	bounds 20
	lidx
	jnz 169
	const.pri 1
	jump 16a
l.169
	zero.pri
l.16a
	jzer 168
	;$exp
	break	; 4960
	const.alt ae8
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 2
	stor.i
	;$exp
l.168		; 4990
	stack 4
	jump 15c
l.16b		; 49a0
	break	; 49a0
	;$lcl curIdx fffffed8
	push.c 0
	;$exp
	break	; 49ac
	;$lcl i fffffed4
	push.c 0
	;$exp
	jump 16e
l.16c		; 49c0
	break	; 49c0
	inc.s fffffed4
	;$exp
l.16e
	load.s.pri fffffed4
	const.alt 6
	jsgeq 16d
	;$exp
	break	; 49e4
	const.alt 694
	load.s.pri fffffed4
	bounds 5
	lidx
	push.pri
	const.alt a64
	load.s.pri c
	bounds 20
	lidx
	pop.alt
	jneq 16f
	;$exp
	break	; 4a30
	load.s.pri fffffed4
	stor.s.pri fffffed8
	;$exp
	break	; 4a44
	jump 16d
l.16f		; 4a50
	jump 16c
l.16d		; 4a58
	stack 4
	break	; 4a60
	load.s.pri fffffed8
	add.c 1
	move.alt
	const.pri 6
	sdiv.alt
	move.pri
	stor.s.pri fffffed8
	;$exp
	break	; 4a90
	const.alt a64
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	const.alt 694
	load.s.pri fffffed8
	bounds 5
	lidx
	pop.alt
	stor.i
	;$exp
	stack 4
	jump 15c
l.170		; 4ae8
	break	; 4ae8
	;$lcl curIdx fffffed8
	push.c 0
	;$exp
	break	; 4af4
	;$lcl i fffffed4
	push.c 0
	;$exp
	jump 173
l.171		; 4b08
	break	; 4b08
	inc.s fffffed4
	;$exp
l.173
	load.s.pri fffffed4
	const.alt 6
	jsgeq 172
	;$exp
	break	; 4b2c
	const.alt 6ac
	load.s.pri fffffed4
	bounds 5
	lidx
	push.pri
	const.alt ae8
	load.s.pri c
	bounds 20
	lidx
	pop.alt
	jneq 174
	;$exp
	break	; 4b78
	load.s.pri fffffed4
	stor.s.pri fffffed8
	;$exp
	break	; 4b8c
	jump 172
l.174		; 4b98
	jump 171
l.172		; 4ba0
	stack 4
	break	; 4ba8
	load.s.pri fffffed8
	add.c 1
	move.alt
	const.pri 6
	sdiv.alt
	move.pri
	stor.s.pri fffffed8
	;$exp
	break	; 4bd8
	const.alt ae8
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	const.alt 6ac
	load.s.pri fffffed8
	bounds 5
	lidx
	pop.alt
	stor.i
	;$exp
	break	; 4c20
	const.alt ae8
	load.s.pri c
	bounds 20
	lidx
	jnz 176
	const.alt 9e0
	load.s.pri c
	bounds 20
	lidx
	jnz 176
	const.pri 1
	jump 177
l.176
	zero.pri
l.177
	jzer 175
	;$exp
	break	; 4c88
	const.alt 9e0
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 8
	stor.i
	;$exp
l.175		; 4cb8
	stack 4
	jump 15c
l.178		; 4cc8
	break	; 4cc8
	push.s c
	;$par
	push.c 4
	call ShowColorMenu
	;$exp
	break	; 4ce4
	const.pri 1
	stack 124
	retn
	jump 15c
l.179		; 4d04
	break	; 4d04
	const.alt c74
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	const.alt c74
	load.s.pri c
	bounds 20
	lidx
	not
	pop.alt
	stor.i
	;$exp
	jump 15c
l.17a		; 4d58
	break	; 4d58
	const.alt d7c
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	const.alt d7c
	load.s.pri c
	bounds 20
	lidx
	add.c 1
	move.alt
	const.pri 7
	sdiv.alt
	move.pri
	pop.alt
	stor.i
	;$exp
	break	; 4dbc
	const.alt e00
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	const.pri 6c4
	push.pri
	const.alt d7c
	load.s.pri c
	bounds 20
	lidx
	bounds 6
	pop.alt
	idxaddr
	move.alt
	load.i
	add
	add.c 40
	load.i
	pop.alt
	stor.i
	;$exp
	break	; 4e38
	const.alt e84
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	const.pri 6c4
	push.pri
	const.alt d7c
	load.s.pri c
	bounds 20
	lidx
	bounds 6
	pop.alt
	idxaddr
	move.alt
	load.i
	add
	add.c 44
	load.i
	pop.alt
	stor.i
	;$exp
	jump 15c
l.17b		; 4ebc
	break	; 4ebc
	push.s c
	;$par
	push.c 4
	call ShowPresetsMenu
	;$exp
	break	; 4ed8
	const.pri 1
	stack 124
	retn
	jump 15c
l.15b		; 4ef8
	casetbl
	case 9 15c
	case 1 15d
	case 2 15e
	case 3 163
	case 4 16b
	case 5 170
	case 6 178
	case 7 179
	case 8 17a
	case 9 17b
l.15c		; 4f4c
	break	; 4f4c
	push.s c
	;$par
	push.c 4
	sysreq.c 15	; is_user_alive
	stack 8
	jzer 17c
	;$exp
	break	; 4f78
	push.s c
	;$par
	push.c 4
	call RedrawCrosshair
	;$exp
l.17c		; 4f94
	break	; 4f94
	push.s c
	;$par
	push.c 4
	call SaveSettings
	;$exp
	break	; 4fb0
	push.s c
	;$par
	push.c 4
	call ShowCrosshairMenu
	;$exp
	break	; 4fcc
	const.pri 1
	stack 124
	retn

	proc	; ShowColorMenu
	break	; 4fe8
	;$lcl id c
	break	; 4fec
	;$lcl title fffffe00
	stack fffffe00
	zero.pri
	addr.alt fffffe00
	fill 200
	break	; 500c
	push.c 2804
	;$par
	push.c 7f
	;$par
	pushaddr fffffe00
	;$par
	push.c c
	sysreq.c 25	; formatex
	stack 10
	;$exp
	break	; 5040
	;$lcl menu fffffdfc
	stack fffffffc
	push.c 0
	;$par
	push.c 28fc
	;$par
	pushaddr fffffe00
	;$par
	push.c c
	sysreq.c 26	; menu_create
	stack 10
	stor.s.pri fffffdfc
	;$exp
	break	; 5084
	;$lcl item fffffcfc
	stack ffffff00
	zero.pri
	addr.alt fffffcfc
	fill 100
	;$lcl sNum fffffcec
	stack fffffff0
	zero.pri
	addr.alt fffffcec
	fill 10
	break	; 50c0
	;$lcl i fffffce8
	push.c 0
	;$exp
	jump 17f
l.17d		; 50d4
	break	; 50d4
	inc.s fffffce8
	;$exp
l.17f
	load.s.pri fffffce8
	const.alt 9
	jsgeq 17e
	;$exp
	break	; 50f8
	push.c 3
	;$par
	pushaddr fffffcec
	;$par
	push.s fffffce8
	;$par
	push.c c
	sysreq.c 2c	; num_to_str
	stack 10
	;$exp
	break	; 512c
	load.s.pri fffffce8
	push.pri
	const.alt b6c
	load.s.pri c
	bounds 20
	lidx
	pop.alt
	jneq 180
	;$exp
	break	; 5164
	const.alt 13c
	load.s.pri fffffce8
	bounds 8
	idxaddr
	move.alt
	load.i
	add
	push.pri
	;$par
	push.c 2944
	;$par
	push.c 3f
	;$par
	pushaddr fffffcfc
	;$par
	push.c 10
	sysreq.c 25	; formatex
	stack 14
	;$exp
	jump 181
l.180		; 51cc
	break	; 51cc
	const.alt 13c
	load.s.pri fffffce8
	bounds 8
	idxaddr
	move.alt
	load.i
	add
	push.pri
	;$par
	push.c 299c
	;$par
	push.c 3f
	;$par
	pushaddr fffffcfc
	;$par
	push.c 10
	sysreq.c 25	; formatex
	stack 14
	;$exp
l.181		; 522c
	break	; 522c
	push.c ffffffff
	;$par
	push.c 0
	;$par
	pushaddr fffffcec
	;$par
	pushaddr fffffcfc
	;$par
	push.s fffffdfc
	;$par
	push.c 14
	sysreq.c 27	; menu_additem
	stack 18
	;$exp
	jump 17d
l.17e		; 5278
	stack 4
	break	; 5280
	const.pri 1
	heap 4
	stor.i
	push.alt
	;$par
	push.c 6
	;$par
	push.s fffffdfc
	;$par
	push.c c
	sysreq.c 28	; menu_setprop
	stack 10
	heap fffffffc
	;$exp
	break	; 52cc
	push.c ffffffff
	;$par
	push.c 0
	;$par
	push.s fffffdfc
	;$par
	push.s c
	;$par
	push.c 10
	sysreq.c 29	; menu_display
	stack 14
	;$exp
	stack 314
	zero.pri
	retn


DATA	; a01
dump 5c 79 5b 4d 65 74 61 43 72 6f 73 73 68 61 69 72 
dump 5d 20 5c 77 d0 92 d1 8b d0 b1 d0 b5 d1 80 d0 b8 
dump d1 82 d0 b5 20 d1 86 d0 b2 d0 b5 d1 82 20 d0 bf 
dump d1 80 d0 b8 d1 86 d0 b5 d0 bb d0 b0 3a 0 4d 65 
dump 6e 75 48 61 6e 64 6c 65 72 5f 43 6f 6c 6f 72 0 
dump 5c 79 25 73 20 5c 64 5b d0 92 d1 8b d0 b1 d1 80 
dump d0 b0 d0 bd 5d 0 25 73 0 

CODE	; 5318
	proc	; MenuHandler_Color
	break	; 531c
	;$lcl item 14
	;$lcl menu 10
	;$lcl id c
	break	; 5320
	load.s.pri 14
	eq.c.pri fffffffd
	jnz 183
	push.s c
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz 183
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz 183
	zero.pri
	jump 184
l.183
	const.pri 1
l.184
	jzer 182
	;$exp
	break	; 53ac
	push.s 10
	;$par
	push.c 4
	sysreq.c 2a	; menu_destroy
	stack 8
	;$exp
	break	; 53d0
	push.s c
	;$par
	push.c 4
	call ShowCrosshairMenu
	;$exp
	break	; 53ec
	const.pri 1
	retn
l.182		; 53fc
	break	; 53fc
	;$lcl data ffffffe8
	stack ffffffe8
	zero.pri
	addr.alt ffffffe8
	fill 18
	;$lcl name fffffee8
	stack ffffff00
	zero.pri
	addr.alt fffffee8
	fill 100
	;$lcl access fffffee4
	push.c 0
	;$exp
	;$lcl callback fffffee0
	push.c 0
	;$exp
	break	; 5448
	pushaddr fffffee0
	;$par
	push.c 3f
	;$par
	pushaddr fffffee8
	;$par
	push.c 5
	;$par
	pushaddr ffffffe8
	;$par
	pushaddr fffffee4
	;$par
	push.s 14
	;$par
	push.s 10
	;$par
	push.c 20
	sysreq.c 2b	; menu_item_getinfo
	stack 24
	;$exp
	break	; 54a4
	;$lcl colorIdx fffffedc
	stack fffffffc
	pushaddr ffffffe8
	;$par
	push.c 4
	sysreq.c 14	; str_to_num
	stack 8
	stor.s.pri fffffedc
	;$exp
	break	; 54d8
	push.s 10
	;$par
	push.c 4
	sysreq.c 2a	; menu_destroy
	stack 8
	;$exp
	break	; 54fc
	load.s.pri fffffedc
	move.alt
	zero.pri
	xchg
	jsless 186
	load.s.pri fffffedc
	const.alt 9
	jsgeq 186
	const.pri 1
	jump 187
l.186
	zero.pri
l.187
	jzer 185
	;$exp
	break	; 5550
	const.alt b6c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	load.s.pri fffffedc
	stor.i
	;$exp
	break	; 5580
	push.s c
	;$par
	push.c 4
	sysreq.c 15	; is_user_alive
	stack 8
	jzer 188
	;$exp
	break	; 55ac
	push.s c
	;$par
	push.c 4
	call RedrawCrosshair
	;$exp
l.188		; 55c8
	break	; 55c8
	push.s c
	;$par
	push.c 4
	call SaveSettings
	;$exp
l.185		; 55e4
	break	; 55e4
	push.s c
	;$par
	push.c 4
	call ShowCrosshairMenu
	;$exp
	break	; 5600
	const.pri 1
	stack 124
	retn

	proc	; ShowPresetsMenu
	break	; 561c
	;$lcl id c
	break	; 5620
	;$lcl title fffffe00
	stack fffffe00
	zero.pri
	addr.alt fffffe00
	fill 200
	break	; 5640
	push.c 29a8
	;$par
	push.c 7f
	;$par
	pushaddr fffffe00
	;$par
	push.c c
	sysreq.c 25	; formatex
	stack 10
	;$exp
	break	; 5674
	;$lcl menu fffffdfc
	stack fffffffc
	push.c 0
	;$par
	push.c 2ab8
	;$par
	pushaddr fffffe00
	;$par
	push.c c
	sysreq.c 26	; menu_create
	stack 10
	stor.s.pri fffffdfc
	;$exp
	break	; 56b8
	push.c ffffffff
	;$par
	push.c 0
	;$par
	push.c 2c30
	;$par
	push.c 2b08
	;$par
	push.s fffffdfc
	;$par
	push.c 14
	sysreq.c 27	; menu_additem
	stack 18
	;$exp
	break	; 56fc
	push.c ffffffff
	;$par
	push.c 0
	;$par
	push.c 2da8
	;$par
	push.c 2c38
	;$par
	push.s fffffdfc
	;$par
	push.c 14
	sysreq.c 27	; menu_additem
	stack 18
	;$exp
	break	; 5740
	push.c ffffffff
	;$par
	push.c 0
	;$par
	push.c 2edc
	;$par
	push.c 2db0
	;$par
	push.s fffffdfc
	;$par
	push.c 14
	sysreq.c 27	; menu_additem
	stack 18
	;$exp
	break	; 5784
	push.c ffffffff
	;$par
	push.c 0
	;$par
	push.c 2fc8
	;$par
	push.c 2ee4
	;$par
	push.s fffffdfc
	;$par
	push.c 14
	sysreq.c 27	; menu_additem
	stack 18
	;$exp
	break	; 57c8
	push.c ffffffff
	;$par
	push.c 0
	;$par
	push.c 30f4
	;$par
	push.c 2fd0
	;$par
	push.s fffffdfc
	;$par
	push.c 14
	sysreq.c 27	; menu_additem
	stack 18
	;$exp
	break	; 580c
	const.pri 1
	heap 4
	stor.i
	push.alt
	;$par
	push.c 6
	;$par
	push.s fffffdfc
	;$par
	push.c c
	sysreq.c 28	; menu_setprop
	stack 10
	heap fffffffc
	;$exp
	break	; 5858
	push.c ffffffff
	;$par
	push.c 0
	;$par
	push.s fffffdfc
	;$par
	push.s c
	;$par
	push.c 10
	sysreq.c 29	; menu_display
	stack 14
	;$exp
	stack 204
	zero.pri
	retn


DATA	; a6a
dump 5c 79 5b 4d 65 74 61 43 72 6f 73 73 68 61 69 72 
dump 5d 20 5c 77 d0 93 d0 be d1 82 d0 be d0 b2 d1 8b 
dump d0 b5 20 d0 bf d1 80 d0 b5 d1 81 d0 b5 d1 82 d1 
dump 8b 20 d0 bf d1 80 d0 b8 d1 86 d0 b5 d0 bb d0 be 
dump d0 b2 3a 0 4d 65 6e 75 48 61 6e 64 6c 65 72 5f 
dump 50 72 65 73 65 74 73 0 31 2e 20 5c 79 43 53 3a 
dump 47 4f 20 43 6c 61 73 73 69 63 20 5c 64 28 d0 97 
dump d0 b5 d0 bb d0 b5 d0 bd d1 8b d0 b9 2c 20 67 61 
dump 70 20 34 2c 20 6c 65 6e 20 38 2c 20 74 68 20 32 
dump 2c 20 d0 be d0 b1 d0 b2 d0 be d0 b4 d0 ba d0 b0 
dump 29 0 31 0 32 2e 20 5c 79 56 61 6c 6f 72 61 6e 
dump 74 20 43 79 61 6e 20 44 6f 74 20 5c 64 28 d0 93 
dump d0 be d0 bb d1 83 d0 b1 d0 be d0 b9 2c 20 d1 82 
dump d0 be d0 bb d1 8c d0 ba d0 be 20 32 70 78 20 d1 
dump 82 d0 be d1 87 d0 ba d0 b0 2c 20 d1 81 20 d0 be 
dump d0 b1 d0 b2 d0 be d0 b4 d0 ba d0 be d0 b9 29 0 
dump 32 0 33 2e 20 5c 79 4d 69 63 72 6f 2d 43 72 6f 
dump 73 73 20 5c 64 28 d0 9b d0 b0 d0 b9 d0 bc 2c 20 
dump d0 bc d0 b8 d0 bd d0 b8 2d d0 ba d1 80 d0 b5 d1 
dump 81 d1 82 d0 b8 d0 ba 2c 20 67 61 70 20 32 2c 20 
dump 6c 65 6e 20 34 2c 20 74 68 20 31 29 0 33 0 34 
dump 2e 20 5c 79 57 69 64 65 20 43 53 20 31 2e 36 20 
dump 5c 64 28 d0 97 d0 b5 d0 bb d0 b5 d0 bd d1 8b d0 
dump b9 2c 20 67 61 70 20 38 2c 20 6c 65 6e 20 31 30 
dump 2c 20 74 68 20 32 29 0 34 0 35 2e 20 5c 79 53 
dump 6e 69 70 65 72 20 4e 6f 2d 5a 6f 6f 6d 20 52 65 
dump 64 20 5c 64 28 d0 9a d1 80 d0 b0 d1 81 d0 bd d1 
dump 8b d0 b9 2c 20 67 61 70 20 32 2c 20 6c 65 6e 20 
dump 36 2c 20 d1 82 d0 be d1 87 d0 ba d0 b0 20 32 70 
dump 78 29 0 35 0 

CODE	; 58a4
	proc	; MenuHandler_Presets
	break	; 58a8
	;$lcl item 14
	;$lcl menu 10
	;$lcl id c
	break	; 58ac
	load.s.pri 14
	eq.c.pri fffffffd
	jnz 18a
	push.s c
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz 18a
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz 18a
	zero.pri
	jump 18b
l.18a
	const.pri 1
l.18b
	jzer 189
	;$exp
	break	; 5938
	push.s 10
	;$par
	push.c 4
	sysreq.c 2a	; menu_destroy
	stack 8
	;$exp
	break	; 595c
	push.s c
	;$par
	push.c 4
	call ShowCrosshairMenu
	;$exp
	break	; 5978
	const.pri 1
	retn
l.189		; 5988
	break	; 5988
	;$lcl data ffffffe8
	stack ffffffe8
	zero.pri
	addr.alt ffffffe8
	fill 18
	;$lcl name fffffee8
	stack ffffff00
	zero.pri
	addr.alt fffffee8
	fill 100
	;$lcl access fffffee4
	push.c 0
	;$exp
	;$lcl callback fffffee0
	push.c 0
	;$exp
	break	; 59d4
	pushaddr fffffee0
	;$par
	push.c 3f
	;$par
	pushaddr fffffee8
	;$par
	push.c 5
	;$par
	pushaddr ffffffe8
	;$par
	pushaddr fffffee4
	;$par
	push.s 14
	;$par
	push.s 10
	;$par
	push.c 20
	sysreq.c 2b	; menu_item_getinfo
	stack 24
	;$exp
	break	; 5a30
	;$lcl preset fffffedc
	stack fffffffc
	pushaddr ffffffe8
	;$par
	push.c 4
	sysreq.c 14	; str_to_num
	stack 8
	stor.s.pri fffffedc
	;$exp
	break	; 5a64
	push.s 10
	;$par
	push.c 4
	sysreq.c 2a	; menu_destroy
	stack 8
	;$exp
	break	; 5a88
	load.s.pri fffffedc
	switch 18c
l.18e		; 5a9c
	break	; 5a9c
	const.alt 8d8
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 1
	stor.i
	;$exp
	break	; 5acc
	const.alt b6c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	zero.pri
	stor.i
	;$exp
	break	; 5af8
	const.alt 95c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 4
	stor.i
	;$exp
	break	; 5b28
	const.alt 9e0
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 8
	stor.i
	;$exp
	break	; 5b58
	const.alt a64
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 2
	stor.i
	;$exp
	break	; 5b88
	const.alt ae8
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	zero.pri
	stor.i
	;$exp
	break	; 5bb4
	const.alt c74
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 1
	stor.i
	;$exp
	break	; 5be4
	push.c 30fc
	;$par
	push.c 3
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 24	; client_print
	stack 10
	;$exp
	jump 18d
l.18f		; 5c20
	break	; 5c20
	const.alt 8d8
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 1
	stor.i
	;$exp
	break	; 5c50
	const.alt b6c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 1
	stor.i
	;$exp
	break	; 5c80
	const.alt 95c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	zero.pri
	stor.i
	;$exp
	break	; 5cac
	const.alt 9e0
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	zero.pri
	stor.i
	;$exp
	break	; 5cd8
	const.alt a64
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 1
	stor.i
	;$exp
	break	; 5d08
	const.alt ae8
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 3
	stor.i
	;$exp
	break	; 5d38
	const.alt c74
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 1
	stor.i
	;$exp
	break	; 5d68
	push.c 31f0
	;$par
	push.c 3
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 24	; client_print
	stack 10
	;$exp
	jump 18d
l.190		; 5da4
	break	; 5da4
	const.alt 8d8
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 1
	stor.i
	;$exp
	break	; 5dd4
	const.alt b6c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 4
	stor.i
	;$exp
	break	; 5e04
	const.alt 95c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 2
	stor.i
	;$exp
	break	; 5e34
	const.alt 9e0
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 4
	stor.i
	;$exp
	break	; 5e64
	const.alt a64
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 1
	stor.i
	;$exp
	break	; 5e94
	const.alt ae8
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	zero.pri
	stor.i
	;$exp
	break	; 5ec0
	const.alt c74
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	zero.pri
	stor.i
	;$exp
	break	; 5eec
	push.c 32f4
	;$par
	push.c 3
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 24	; client_print
	stack 10
	;$exp
	jump 18d
l.191		; 5f28
	break	; 5f28
	const.alt 8d8
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 1
	stor.i
	;$exp
	break	; 5f58
	const.alt b6c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	zero.pri
	stor.i
	;$exp
	break	; 5f84
	const.alt 95c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 8
	stor.i
	;$exp
	break	; 5fb4
	const.alt 9e0
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri a
	stor.i
	;$exp
	break	; 5fe4
	const.alt a64
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 2
	stor.i
	;$exp
	break	; 6014
	const.alt ae8
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	zero.pri
	stor.i
	;$exp
	break	; 6040
	const.alt c74
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	zero.pri
	stor.i
	;$exp
	break	; 606c
	push.c 33e0
	;$par
	push.c 3
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 24	; client_print
	stack 10
	;$exp
	jump 18d
l.192		; 60a8
	break	; 60a8
	const.alt 8d8
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 1
	stor.i
	;$exp
	break	; 60d8
	const.alt b6c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 2
	stor.i
	;$exp
	break	; 6108
	const.alt 95c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 2
	stor.i
	;$exp
	break	; 6138
	const.alt 9e0
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 6
	stor.i
	;$exp
	break	; 6168
	const.alt a64
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 2
	stor.i
	;$exp
	break	; 6198
	const.alt ae8
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 2
	stor.i
	;$exp
	break	; 61c8
	const.alt c74
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 1
	stor.i
	;$exp
	break	; 61f8
	const.alt cf8
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 1
	stor.i
	;$exp
	break	; 6228
	push.c 34cc
	;$par
	push.c 3
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 24	; client_print
	stack 10
	;$exp
	jump 18d
l.18c		; 6264
	casetbl
	case 5 18d
	case 1 18e
	case 2 18f
	case 3 190
	case 4 191
	case 5 192
l.18d		; 6298
	break	; 6298
	push.s c
	;$par
	push.c 4
	sysreq.c 15	; is_user_alive
	stack 8
	jzer 193
	;$exp
	break	; 62c4
	push.s c
	;$par
	push.c 4
	call RedrawCrosshair
	;$exp
l.193		; 62e0
	break	; 62e0
	push.s c
	;$par
	push.c 4
	call SaveSettings
	;$exp
	break	; 62fc
	push.s c
	;$par
	push.c 4
	call ShowCrosshairMenu
	;$exp
	break	; 6318
	const.pri 1
	stack 124
	retn


DATA	; c3f
dump 5b 4d 65 74 61 43 72 6f 73 73 68 61 69 72 5d 20 
dump d0 9f d1 80 d0 b8 d0 bc d0 b5 d0 bd d0 b5 d0 bd 
dump 20 d0 bf d1 80 d0 b5 d1 81 d0 b5 d1 82 3a 20 43 
dump 53 3a 47 4f 20 43 6c 61 73 73 69 63 0 5b 4d 65 
dump 74 61 43 72 6f 73 73 68 61 69 72 5d 20 d0 9f d1 
dump 80 d0 b8 d0 bc d0 b5 d0 bd d0 b5 d0 bd 20 d0 bf 
dump d1 80 d0 b5 d1 81 d0 b5 d1 82 3a 20 56 61 6c 6f 
dump 72 61 6e 74 20 43 79 61 6e 20 44 6f 74 0 5b 4d 
dump 65 74 61 43 72 6f 73 73 68 61 69 72 5d 20 d0 9f 
dump d1 80 d0 b8 d0 bc d0 b5 d0 bd d0 b5 d0 bd 20 d0 
dump bf d1 80 d0 b5 d1 81 d0 b5 d1 82 3a 20 4d 69 63 
dump 72 6f 2d 43 72 6f 73 73 0 5b 4d 65 74 61 43 72 
dump 6f 73 73 68 61 69 72 5d 20 d0 9f d1 80 d0 b8 d0 
dump bc d0 b5 d0 bd d0 b5 d0 bd 20 d0 bf d1 80 d0 b5 
dump d1 81 d0 b5 d1 82 3a 20 57 69 64 65 20 43 53 20 
dump 31 2e 36 0 5b 4d 65 74 61 43 72 6f 73 73 68 61 
dump 69 72 5d 20 d0 9f d1 80 d0 b8 d0 bc d0 b5 d0 bd 
dump d0 b5 d0 bd 20 d0 bf d1 80 d0 b5 d1 81 d0 b5 d1 
dump 82 3a 20 53 6e 69 70 65 72 20 4e 6f 2d 5a 6f 6f 
dump 6d 20 52 65 64 0 

CODE	; 6330
	proc	; LoadSettings
	break	; 6334
	;$lcl id c
	break	; 6338
	load.pri 1014
	eq.c.pri ffffffff
	jnz 195
	push.s c
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz 195
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz 195
	zero.pri
	jump 196
l.195
	const.pri 1
l.196
	jzer 194
	;$exp
	break	; 63c4
	zero.pri
	retn
l.194		; 63d0
	break	; 63d0
	;$lcl authid ffffff70
	stack ffffff70
	zero.pri
	addr.alt ffffff70
	fill 90
	break	; 63f0
	push.c 23
	;$par
	pushaddr ffffff70
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 2d	; get_user_authid
	stack 10
	;$exp
	break	; 6424
	push.c 0
	;$par
	push.c 35d4
	;$par
	pushaddr ffffff70
	;$par
	push.c c
	sysreq.c 2e	; equal
	stack 10
	jnz 198
	push.c 0
	;$par
	push.c 35e4
	;$par
	pushaddr ffffff70
	;$par
	push.c c
	sysreq.c 2e	; equal
	stack 10
	jnz 198
	addr.pri ffffff70
	load.i
	jzer 198
	zero.pri
	jump 199
l.198
	const.pri 1
l.199
	jzer 197
	;$exp
	break	; 64c8
	push.c 23
	;$par
	pushaddr ffffff70
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 2f	; get_user_name
	stack 10
	;$exp
l.197		; 64fc
	break	; 64fc
	;$lcl vaultData fffffd70
	stack fffffe00
	zero.pri
	addr.alt fffffd70
	fill 200
	break	; 651c
	const.pri 7f
	heap 4
	stor.i
	push.alt
	;$par
	pushaddr fffffd70
	;$par
	pushaddr ffffff70
	;$par
	push 1014
	;$par
	push.c 10
	sysreq.c 30	; nvault_get
	stack 14
	heap fffffffc
	jzer 19a
	;$exp
	break	; 6578
	;$lcl sEnabled fffffd60
	stack fffffff0
	zero.pri
	addr.alt fffffd60
	fill 10
	;$lcl sGap fffffd48
	stack ffffffe8
	zero.pri
	addr.alt fffffd48
	fill 18
	;$lcl sLen fffffd30
	stack ffffffe8
	zero.pri
	addr.alt fffffd30
	fill 18
	;$lcl sTh fffffd18
	stack ffffffe8
	zero.pri
	addr.alt fffffd18
	fill 18
	;$lcl sDot fffffd00
	stack ffffffe8
	zero.pri
	addr.alt fffffd00
	fill 18
	;$lcl sColor fffffce8
	stack ffffffe8
	zero.pri
	addr.alt fffffce8
	fill 18
	;$lcl sAlpha fffffcd0
	stack ffffffe8
	zero.pri
	addr.alt fffffcd0
	fill 18
	;$lcl sOutline fffffcc0
	stack fffffff0
	zero.pri
	addr.alt fffffcc0
	fill 10
	;$lcl sSniper fffffcb0
	stack fffffff0
	zero.pri
	addr.alt fffffcb0
	fill 10
	break	; 6678
	const.pri 3
	heap 4
	stor.i
	push.alt
	;$par
	pushaddr fffffcb0
	;$par
	const.pri 3
	heap 4
	stor.i
	push.alt
	;$par
	pushaddr fffffcc0
	;$par
	const.pri 5
	heap 4
	stor.i
	push.alt
	;$par
	pushaddr fffffcd0
	;$par
	const.pri 5
	heap 4
	stor.i
	push.alt
	;$par
	pushaddr fffffce8
	;$par
	const.pri 5
	heap 4
	stor.i
	push.alt
	;$par
	pushaddr fffffd00
	;$par
	const.pri 5
	heap 4
	stor.i
	push.alt
	;$par
	pushaddr fffffd18
	;$par
	const.pri 5
	heap 4
	stor.i
	push.alt
	;$par
	pushaddr fffffd30
	;$par
	const.pri 5
	heap 4
	stor.i
	push.alt
	;$par
	pushaddr fffffd48
	;$par
	const.pri 3
	heap 4
	stor.i
	push.alt
	;$par
	pushaddr fffffd60
	;$par
	pushaddr fffffd70
	;$par
	push.c 4c
	sysreq.c 31	; parse
	stack 50
	heap ffffffdc
	;$exp
	break	; 67c4
	const.alt 8d8
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	pushaddr fffffd60
	;$par
	push.c 4
	sysreq.c 14	; str_to_num
	stack 8
	pop.alt
	stor.i
	;$exp
	break	; 6810
	const.alt 95c
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	pushaddr fffffd48
	;$par
	push.c 4
	sysreq.c 14	; str_to_num
	stack 8
	pop.alt
	stor.i
	;$exp
	break	; 685c
	const.alt 9e0
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	pushaddr fffffd30
	;$par
	push.c 4
	sysreq.c 14	; str_to_num
	stack 8
	pop.alt
	stor.i
	;$exp
	break	; 68a8
	const.alt a64
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	pushaddr fffffd18
	;$par
	push.c 4
	sysreq.c 14	; str_to_num
	stack 8
	pop.alt
	stor.i
	;$exp
	break	; 68f4
	const.alt ae8
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	pushaddr fffffd00
	;$par
	push.c 4
	sysreq.c 14	; str_to_num
	stack 8
	pop.alt
	stor.i
	;$exp
	break	; 6940
	const.alt b6c
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	pushaddr fffffce8
	;$par
	push.c 4
	sysreq.c 14	; str_to_num
	stack 8
	pop.alt
	stor.i
	;$exp
	break	; 698c
	const.alt bf0
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	pushaddr fffffcd0
	;$par
	push.c 4
	sysreq.c 14	; str_to_num
	stack 8
	pop.alt
	stor.i
	;$exp
	break	; 69d8
	const.alt c74
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	pushaddr fffffcc0
	;$par
	push.c 4
	sysreq.c 14	; str_to_num
	stack 8
	pop.alt
	stor.i
	;$exp
	break	; 6a24
	const.alt cf8
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	pushaddr fffffcb0
	;$par
	push.c 4
	sysreq.c 14	; str_to_num
	stack 8
	pop.alt
	stor.i
	;$exp
	break	; 6a70
	const.alt a64
	load.s.pri c
	bounds 20
	lidx
	move.alt
	const.pri 1
	jsleq 19b
	;$exp
	break	; 6aa4
	const.alt a64
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri 2
	stor.i
	;$exp
l.19b		; 6ad4
	break	; 6ad4
	const.alt b6c
	load.s.pri c
	bounds 20
	lidx
	move.alt
	zero.pri
	xchg
	sless
	jnz 19d
	const.alt b6c
	load.s.pri c
	bounds 20
	lidx
	move.alt
	const.pri 9
	xchg
	sgeq
	jnz 19d
	zero.pri
	jump 19e
l.19d
	const.pri 1
l.19e
	jzer 19c
	;$exp
	break	; 6b60
	const.alt b6c
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	zero.pri
	stor.i
	;$exp
l.19c		; 6b8c
	break	; 6b8c
	const.alt bf0
	load.s.pri c
	bounds 20
	lidx
	move.alt
	zero.pri
	jsless 19f
	;$exp
	break	; 6bbc
	const.alt bf0
	load.s.pri c
	bounds 20
	idxaddr
	move.alt
	const.pri ff
	stor.i
	;$exp
l.19f		; 6bec
	stack c0
l.19a		; 6bf4
	stack 290
	zero.pri
	retn


DATA	; d75
dump 42 4f 54 0 56 41 4c 56 45 5f 49 44 5f 4c 41 4e 
dump 0 

CODE	; 6c04
	proc	; SaveSettings
	break	; 6c08
	;$lcl id c
	break	; 6c0c
	load.pri 1014
	eq.c.pri ffffffff
	jnz 1a1
	push.s c
	;$par
	push.c 4
	sysreq.c 12	; is_user_connected
	stack 8
	not
	jnz 1a1
	push.s c
	;$par
	push.c 4
	sysreq.c 10	; is_user_bot
	stack 8
	jnz 1a1
	zero.pri
	jump 1a2
l.1a1
	const.pri 1
l.1a2
	jzer 1a0
	;$exp
	break	; 6c98
	zero.pri
	retn
l.1a0		; 6ca4
	break	; 6ca4
	;$lcl authid ffffff70
	stack ffffff70
	zero.pri
	addr.alt ffffff70
	fill 90
	break	; 6cc4
	push.c 23
	;$par
	pushaddr ffffff70
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 2d	; get_user_authid
	stack 10
	;$exp
	break	; 6cf8
	push.c 0
	;$par
	push.c 3618
	;$par
	pushaddr ffffff70
	;$par
	push.c c
	sysreq.c 2e	; equal
	stack 10
	jnz 1a4
	push.c 0
	;$par
	push.c 3628
	;$par
	pushaddr ffffff70
	;$par
	push.c c
	sysreq.c 2e	; equal
	stack 10
	jnz 1a4
	addr.pri ffffff70
	load.i
	jzer 1a4
	zero.pri
	jump 1a5
l.1a4
	const.pri 1
l.1a5
	jzer 1a3
	;$exp
	break	; 6d9c
	push.c 23
	;$par
	pushaddr ffffff70
	;$par
	push.s c
	;$par
	push.c c
	sysreq.c 2f	; get_user_name
	stack 10
	;$exp
l.1a3		; 6dd0
	break	; 6dd0
	;$lcl vaultData fffffd70
	stack fffffe00
	zero.pri
	addr.alt fffffd70
	fill 200
	break	; 6df0
	const.alt cf8
	load.s.pri c
	bounds 20
	lidx
	jzer 1aa
	const.pri 1
	jump 1ab
l.1aa
	zero.pri
l.1ab
	heap 4
	stor.i
	push.alt
	;$par
	const.alt c74
	load.s.pri c
	bounds 20
	lidx
	jzer 1a8
	const.pri 1
	jump 1a9
l.1a8
	zero.pri
l.1a9
	heap 4
	stor.i
	push.alt
	;$par
	const.alt bf0
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	;$par
	const.alt b6c
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	;$par
	const.alt ae8
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	;$par
	const.alt a64
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	;$par
	const.alt 9e0
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	;$par
	const.alt 95c
	load.s.pri c
	bounds 20
	idxaddr
	push.pri
	;$par
	const.alt 8d8
	load.s.pri c
	bounds 20
	lidx
	jzer 1a6
	const.pri 1
	jump 1a7
l.1a6
	zero.pri
l.1a7
	heap 4
	stor.i
	push.alt
	;$par
	push.c 365c
	;$par
	push.c 7f
	;$par
	pushaddr fffffd70
	;$par
	push.c 30
	sysreq.c 25	; formatex
	stack 34
	heap fffffff4
	;$exp
	break	; 6fc4
	pushaddr fffffd70
	;$par
	pushaddr ffffff70
	;$par
	push 1014
	;$par
	push.c c
	sysreq.c 32	; nvault_set
	stack 10
	;$exp
	stack 290
	zero.pri
	retn


DATA	; d86
dump 42 4f 54 0 56 41 4c 56 45 5f 49 44 5f 4c 41 4e 
dump 0 25 64 20 25 64 20 25 64 20 25 64 20 25 64 20 
dump 25 64 20 25 64 20 25 64 20 25 64 0 

STKSIZE 1000
