#include "core.h"
#include <stdio.h>
int detect(int n,int m,int a[MAX_JOBS][MAX_RES],int q[MAX_JOBS][MAX_RES],int *total,int *dead){int w[MAX_RES],mark[MAX_JOBS]={0},i,j,changed,count=0;for(j=0;j<m;j++){w[j]=total[j];for(i=0;i<n;i++)w[j]-=a[i][j];if(w[j]<0)return -1;}for(i=0;i<n;i++){int zero=1;for(j=0;j<m;j++)if(a[i][j])zero=0;if(zero)mark[i]=1;}do{changed=0;for(i=0;i<n;i++)if(!mark[i]){int can=1;for(j=0;j<m;j++)if(q[i][j]>w[j])can=0;if(can){mark[i]=1;changed=1;for(j=0;j<m;j++)w[j]+=a[i][j];}}}while(changed);for(i=0;i<n;i++)if(!mark[i])dead[count++]=i;printf("%s\n",count?"Deadlock detected":"No Deadlock possible");return count;}
#ifdef DEMO
int main(void){int a[MAX_JOBS][MAX_RES]={{1,0},{0,1}},q[MAX_JOBS][MAX_RES]={{0,1},{1,0}},r[]={1,1},d[MAX_JOBS];if(detect(2,2,a,q,r,d)!=2)return 1;q[0][1]=0;return detect(2,2,a,q,r,d)!=0;}
#endif
