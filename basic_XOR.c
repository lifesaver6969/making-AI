#include<stdio.h>
#include <math.h>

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

int fire(float sum , float treshold){
    float a;
    a= 1/(exp(-(sum-treshold)));
    return a;
}

int main(void){
    N1 = a*input1 + c*input2;
    N2 = b*input1 + d*input2;

    N1= fire(N1,T1);
    N2= fire(N2,T2);

    N3 = N1*e + N2*f;

    N3= fire(N3,T3);

    printf("%.0f",N3);
    return 0;
}