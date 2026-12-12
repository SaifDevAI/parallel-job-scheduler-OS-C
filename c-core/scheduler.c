#include "core.h"
#include <stdio.h>
#include <limits.h>
/* Caller supplies time units. Images can opt out of RR preemption. */
int turn_size(int remaining,int quantum){return remaining<quantum?remaining:quantum;}
int schedule_jobs(int n,const int *at,const int *bt,const int *non_preemptive,int alg,int quantum,int *order,int *wt,int *tat) {
    int rem[MAX_JOBS], added[MAX_JOBS]={0}, queue[100000], head=0,tail=0;
    int done=0,time=0,count=0,i;
    for(i=0;i<n;i++) rem[i]=bt[i];
    while(done<n) {
        int p=-1;
        if(alg==2) {
            /* Arrival ties retain input order. */
            for(;;) {
                int next=-1;
                for(i=0;i<n;i++) if(!added[i] && at[i]<=time && (next<0 || at[i]<at[next])) next=i;
                if(next<0) break;
                if(tail>=100000) return -1;
                queue[tail++]=next; added[next]=1;
            }
            if(head<tail) p=queue[head++];
        } else for(i=0;i<n;i++) if(rem[i]>0 && at[i]<=time) {
            if(p<0 || (alg==0 && at[i]<at[p]) || (alg==1 && (bt[i]<bt[p] || (bt[i]==bt[p] && at[i]<at[p])))) p=i;
        }
        if(p<0) {
            int next=INT_MAX;
            for(i=0;i<n;i++) if(rem[i]>0 && at[i]>time && at[i]<next) next=at[i];
            if(next==INT_MAX) return -1;
            time=next; continue;
        }
        if(count>=100000) return -1;
        order[count++]=p;
        int run=alg==2 && (!non_preemptive || !non_preemptive[p]) ? turn_size(rem[p],quantum) : rem[p];
        time+=run; rem[p]-=run;
        if(!rem[p]) { tat[p]=time-at[p]; wt[p]=tat[p]-bt[p]; done++; }
        else {
            for(;;) { int next=-1;
                for(i=0;i<n;i++) if(!added[i] && at[i]<=time && (next<0 || at[i]<at[next])) next=i;
                if(next<0) break;
                if(tail>=100000) return -1;
                queue[tail++]=next; added[next]=1;
            }
            if(tail>=100000) return -1;
            queue[tail++]=p;
        }
    }
    return count;
}
int schedule_core(int n,const int *at,const int *bt,int alg,int quantum,int *order,int *wt,int *tat) {
    return schedule_jobs(n,at,bt,NULL,alg,quantum,order,wt,tat);
}
#ifdef DEMO
int main(void) { int at[]={0,0,0,0},bt[]={6,2,4,3},o[100000],w[4],t[4],a,i; for(a=0;a<3;a++){int n=schedule_core(4,at,bt,a,2,o,w,t);double sum=0;for(i=0;i<n;i++)printf("P%d ",o[i]);for(i=0;i<4;i++)sum+=w[i];printf("average WT %.2f\n",sum/4);}return 0;}
#endif
