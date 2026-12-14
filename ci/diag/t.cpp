#include <cstdint>
void widen(const int32_t* a, int64_t* b, int n){ for(int i=0;i<n;++i) b[i]=a[i]; }
void mul(int32_t* a, const int32_t* b, int n){ for(int i=0;i<n;++i) a[i]*=b[i]; }
void mn(uint32_t* a, const uint32_t* b, int n){ for(int i=0;i<n;++i) a[i]= a[i]<b[i]?a[i]:b[i]; }
