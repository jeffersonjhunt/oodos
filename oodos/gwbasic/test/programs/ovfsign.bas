10 REM an overflow's infinity, signed or not: MKS$'s bytes in hex
20 B!=CVS(CHR$(0)+CHR$(0)+CHR$(64)+CHR$(129))
30 A!=CVS(CHR$(0)+CHR$(0)+CHR$(192)+CHR$(255)) : C!=A!*B! : PRINT "-1.5*2^126 * 1.5:";
40 X$=MKS$(C!) : PRINT " ";HEX$(ASC(X$));" ";HEX$(ASC(MID$(X$,2,1)));" ";HEX$(ASC(MID$(X$,3,1)));" ";HEX$(ASC(RIGHT$(X$,1)))
50 A!=CVS(CHR$(0)+CHR$(0)+CHR$(64)+CHR$(255)) : C!=A!*B! : PRINT "1.5*2^126 * 1.5:";
60 X$=MKS$(C!) : PRINT " ";HEX$(ASC(X$));" ";HEX$(ASC(MID$(X$,2,1)));" ";HEX$(ASC(MID$(X$,3,1)));" ";HEX$(ASC(RIGHT$(X$,1)))
70 A!=CVS(CHR$(255)+CHR$(255)+CHR$(255)+CHR$(255)) : B!=CVS(CHR$(1)+CHR$(0)+CHR$(0)+CHR$(129))
80 C!=A!*B! : PRINT "-max * (1+2^-23):";
90 X$=MKS$(C!) : PRINT " ";HEX$(ASC(X$));" ";HEX$(ASC(MID$(X$,2,1)));" ";HEX$(ASC(MID$(X$,3,1)));" ";HEX$(ASC(RIGHT$(X$,1)))
100 A!=CVS(CHR$(0)+CHR$(0)+CHR$(128)+CHR$(255)) : B!=CVS(CHR$(0)+CHR$(0)+CHR$(0)+CHR$(131))
110 C!=A!*B! : PRINT "-2^126 * 4:";
120 X$=MKS$(C!) : PRINT " ";HEX$(ASC(X$));" ";HEX$(ASC(MID$(X$,2,1)));" ";HEX$(ASC(MID$(X$,3,1)));" ";HEX$(ASC(RIGHT$(X$,1)))
130 A!=CVS(CHR$(255)+CHR$(255)+CHR$(255)+CHR$(255)) : C!=A!+A! : PRINT "-max + -max:";
140 X$=MKS$(C!) : PRINT " ";HEX$(ASC(X$));" ";HEX$(ASC(MID$(X$,2,1)));" ";HEX$(ASC(MID$(X$,3,1)));" ";HEX$(ASC(RIGHT$(X$,1)))
