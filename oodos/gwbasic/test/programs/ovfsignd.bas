10 REM a double overflow's infinity, signed or not: MKD$'s bytes in hex
20 M$=STRING$(8,255) : P$=STRING$(6,255)+CHR$(127)+CHR$(255) : H$=STRING$(7,0)+CHR$(128) : K%=0
30 K%=K%+1
40 IF K%=1 THEN A#=CVD(M$) : B#=CVD(STRING$(7,0)+CHR$(130)) : O%=1 : L$="-max# * 2"
50 IF K%=2 THEN A#=CVD(P$) : B#=CVD(STRING$(7,0)+CHR$(130)) : O%=1 : L$="max# * 2"
60 IF K%=3 THEN A#=CVD(STRING$(6,0)+CHR$(192)+CHR$(255)) : B#=CVD(STRING$(6,0)+CHR$(64)+CHR$(129)) : O%=1 : L$="-1.5*2^126 * 1.5"
70 IF K%=4 THEN A#=CVD(M$) : B#=CVD(CHR$(1)+STRING$(6,0)+CHR$(129)) : O%=1 : L$="-max# * (1+2^-55)"
80 IF K%=5 THEN A#=CVD(M$) : B#=CVD(M$) : O%=2 : L$="-max# + -max#"
90 IF K%=6 THEN A#=CVD(M$) : B#=CVD(P$) : O%=3 : L$="-max# - max#"
100 IF K%=7 THEN A#=CVD(M$) : B#=CVD(H$) : O%=4 : L$="-max# / .5"
110 IF K%=8 THEN A#=CVD(P$) : B#=CVD(H$) : O%=4 : L$="max# / .5"
120 IF K%=9 THEN A#=CVD(M$) : B#=CVD(STRING$(7,0)+CHR$(119)) : O%=4 : L$="-max# / 2^-10"
130 IF K%=10 THEN A#=CVD(STRING$(6,0)+CHR$(128)+CHR$(255)) : B#=CVD(H$) : O%=4 : L$="-2^126 / .5"
140 IF K%=11 THEN A#=CVD(STRING$(2,0)+CHR$(16)+STRING$(3,0)+CHR$(128)+CHR$(255)) : B#=CVD(H$) : O%=4 : L$="-2^126*(1+2^-35) / .5"
150 IF K%=12 THEN A#=CVD(STRING$(4,0)+CHR$(8)+CHR$(0)+CHR$(128)+CHR$(255)) : B#=CVD(H$) : O%=4 : L$="-2^126*(1+2^-20) / .5"
200 IF O%=1 THEN C#=A#*B#
210 IF O%=2 THEN C#=A#+B#
220 IF O%=3 THEN C#=A#-B#
230 IF O%=4 THEN C#=A#/B#
240 X$=MKD$(C#) : PRINT L$;":"; : I%=1
250 PRINT " ";HEX$(ASC(MID$(X$,I%))); : I%=I%+1 : IF I%<9 THEN GOTO 250
260 PRINT : IF K%<12 THEN GOTO 30
