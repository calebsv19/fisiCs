int x; const int e=0; int f(void){return __atomic_compare_exchange_n(&x,&e,1,0,0,0);}
