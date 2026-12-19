#TMC_RT_H
#STEP
#PARM
 ANGLE_UNIT gradus;
 FREQ_UNIT  GHz;
 LONG_UNIT  mm;
 TIME_UNIT  ns;
 DELTA  3;
 TIME   0.; 30;
 X_MIN  0.0;
 X_MAX  198;
 Y_MIN  0.0;
 Y_MAX  84;
 FREQ   3.6;
#END_PARM

#TOPOLOGY
 BLOCK 1;
  RECT_STAT METAL; 0; 198; 9; 12;
 END_B
 BLOCK 2;
  RECT_STAT METAL; 0; 198; 72; 75;
 END_B
 BLOCK 7;
  INPUT_X ; 12; 72; 0; 13; 1; 0;
 END_B
 BLOCK 13;
  RECT_STAT METAL; 150; 153; 9; 75;
 END_B
 BLOCK 12;
  INPUT_X ; 12; 72; 9000; 9999; 0; 0;
 END_B
#END_TOPOLOGY

#LINK_LIST
 T 1;  0.0; 0.0;
 T 2;  0.0; 0.0;
 T 7;  0.0; 0.0;
 T 13; 0.0; 0.0;
 T 12; 198; 0.0;
#END_LINK

#OUTPUT
 FILE short_h;
 SMATRIX short_h; 3.6; 7; 12;
#END_OUTPUT
#END_STEP

#EOF
