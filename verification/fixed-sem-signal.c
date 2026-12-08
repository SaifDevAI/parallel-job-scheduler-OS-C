#define main original_fault_probe
#include "sem-signal-probe.c"
#undef main
int main(void){int old_status=original_fault_probe();printf("FIXED SIGNAL: early=%d posted=%d legacy_fault_detector_exit=%d\n",early,atomic_load(&posted),old_status);return early!=0||atomic_load(&posted)!=1||old_status!=1;}
