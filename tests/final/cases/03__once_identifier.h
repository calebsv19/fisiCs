#pragma once
struct OnceRecord { int once; };
static int once;
static int once_function(int once) { return once+1; }
