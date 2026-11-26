#include<stdio.h>

int input1 =0;
int input2 =0;

float a = 1;
float b = -1;
float c = 1;
float d = -1;
float e = 1;
float f = 1;

float T1,T2,T3;
float N1,N2,N3;

int main(void){
    N1 = a*input1 + c*input2;
    N2 = b*input1 + d*input2;

    if (N1 >= 1){
        N1 = 1;
    }
    else{
        N1 =0;
    }

    if (N2 >= -1){
        N2=1;
    }
    else{
        N2 =0;
    }

    N3 = N1*e + N2*f;

    if (N3 >= 2){
        N3 = 1;
    }
    else{
        N3=0;
    }
    printf("%.0f",N3);
    return 0;
}