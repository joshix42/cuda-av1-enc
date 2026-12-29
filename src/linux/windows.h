// Linux stand-in for the few Win32 calls cuav1enc uses. Only build.sh puts this folder on the include path.
#pragma once
#include <dlfcn.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#define __stdcall
#define WINAPI
#define MAX_PATH 4096
typedef void* HMODULE; typedef unsigned DWORD; typedef void* HANDLE;
typedef union { long long QuadPart; } LARGE_INTEGER;
#define GENERIC_READ 0
#define FILE_SHARE_READ 0
#define OPEN_EXISTING 0
#define FILE_FLAG_SEQUENTIAL_SCAN 0
#define PAGE_READONLY 0
#define FILE_MAP_READ 0
#define MOVEFILE_REPLACE_EXISTING 0
#define LOAD_WITH_ALTERED_SEARCH_PATH 0
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#ifndef NVRTC_LIB
#define NVRTC_LIB "libnvrtc.so.12" // build.sh sets the full path
#endif
static inline HMODULE LoadLibraryA(const char*n){ const char*l=!strcmp(n,"nvcuda.dll")?"libcuda.so.1":!strcmp(n,"nvEncodeAPI64.dll")?"libnvidia-encode.so.1":!strncmp(n,"nvrtc64",7)?NVRTC_LIB:0; void*h=l?dlopen(l,RTLD_NOW|RTLD_LOCAL):0; return h||strncmp(n,"nvrtc64",7)?h:dlopen("libnvrtc.so.12",RTLD_NOW|RTLD_LOCAL); }
static inline HMODULE LoadLibraryExA(const char*,void*,int){ return 0; }
static inline void* GetProcAddress(HMODULE m,const char*n){ return dlsym(m,n); }
static inline HANDLE CreateFileA(const char*p,int,int,void*,int,int,void*){ return (HANDLE)(intptr_t)::open(p,O_RDONLY|O_CLOEXEC); }
static inline int GetFileSizeEx(HANDLE h,LARGE_INTEGER*s){ struct stat t; if(fstat((int)(intptr_t)h,&t)) return 0; s->QuadPart=t.st_size; return 1; }
static inline HANDLE CreateFileMappingA(HANDLE h,void*,int,int,int,void*){ return h; }
static inline void* MapViewOfFile(HANDLE h,int,int,int,size_t){ LARGE_INTEGER s; if(!GetFileSizeEx(h,&s)) return 0; void*p=mmap(0,s.QuadPart,PROT_READ,MAP_SHARED,(int)(intptr_t)h,0); return p==MAP_FAILED?0:p; }
static inline int CreateDirectoryA(const char*p,void*){ return !mkdir(p,0755); }
static inline int MoveFileExA(const char*a,const char*b,int){ return !rename(a,b); }
static inline unsigned GetCurrentProcessId(){ return (unsigned)getpid(); }
static inline DWORD GetModuleFileNameA(void*,char*b,DWORD n){ ssize_t k=readlink("/proc/self/exe",b,n-1); if(k<0) k=0; b[k]=0; return (DWORD)k; }
static inline int QueryPerformanceCounter(LARGE_INTEGER*q){ timespec t; clock_gettime(CLOCK_MONOTONIC,&t); q->QuadPart=t.tv_sec*1000000000ll+t.tv_nsec; return 1; }
static inline int QueryPerformanceFrequency(LARGE_INTEGER*q){ q->QuadPart=1000000000; return 1; }
static inline void Sleep(unsigned ms){ usleep(ms*1000); }
#define _O_BINARY 0
#define _setmode(a,b) ((void)0)
#define _fseeki64 fseeko
#define _ftelli64 ftello
static inline unsigned char _BitScanReverse(unsigned long*i,unsigned long v){ if(!v) return 0; *i=63-__builtin_clzl(v); return 1; }
