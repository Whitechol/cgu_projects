#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <cuda_runtime.h>

#define BLOCK_SIZE      256
#define SORT_BLOCK      1024
#define NUM_GROUPS      1000

/* 找出最大值的kernel函式 */
__global__ void groupMaxKernel(const int * __restrict__ d_data, int * __restrict__ d_max, int groupSize) {
    extern __shared__ int sdata[];

    const int gid   = blockIdx.x;
    const int tid   = threadIdx.x;
    const int base  = gid * groupSize;

    /* 將資料平均分配給每個thread來找出局部最大值 */
    int localMax = INT_MIN;
    for (int i = tid; i < groupSize; i += BLOCK_SIZE) {
        int val = d_data[base + i];
        if (val > localMax) localMax = val;
    }
    sdata[tid] = localMax;
    __syncthreads();

    /* 以對半拆的方式來找出最大值 */
    for (int stride = BLOCK_SIZE >> 1; stride > 0; stride >>= 1) {
        if (tid < stride) {
            if (sdata[tid + stride] > sdata[tid])
                sdata[tid] = sdata[tid + stride];
        }
        __syncthreads();
    }

    /* thread 0 把結果寫進d_max */
    if (tid == 0) d_max[gid] = sdata[0];
}

/* 計算差值的kernel函式 */
__global__ void computeDiffKernel(const int * __restrict__ d_data, const int * __restrict__ d_max, int * __restrict__ d_diff, int N, int groupSize) {
    const int idx = blockIdx.x * BLOCK_SIZE + threadIdx.x;
    if (idx >= N) return;

    const int gid = idx / groupSize;
    d_diff[idx] = d_max[gid] - d_data[idx];
}

/* Bitonic Sort的第一步kernel函式: 將資料分成多個tile來分別排序 */
__global__ void bitonicLocalSortKernel(int * __restrict__ d_data, int N) {
    extern __shared__ int tile[];

    const int tid  = threadIdx.x;
    const int base = blockIdx.x * (2 * SORT_BLOCK);

    int idx0 = base + tid;
    int idx1 = base + tid + SORT_BLOCK;

    /* 載入資料，邊界外填INT_MAX(排到最尾端) */
    tile[tid] = (idx0 < N) ? d_data[idx0] : INT_MAX;
    tile[tid + SORT_BLOCK] = (idx1 < N) ? d_data[idx1] : INT_MAX;
    __syncthreads();

    /* k=合併後的序列長度 */
    for (int k = 2; k <= 2 * SORT_BLOCK; k <<= 1) {
        /* j=比較的距離 */
        for (int j = k >> 1; j > 0; j >>= 1) {
            /* 處理前半段 */
            {
                int i = tid;
                int partner = i ^ j;
                if (partner > i) {
                    int global_i = base + i;
                    bool asc = ((global_i & k) == 0);
                    if ((tile[i] > tile[partner]) == asc) {
                        int tmp = tile[i]; tile[i] = tile[partner]; tile[partner] = tmp;
                    }
                }
            }
            /* 處理後半段 */
            {
                int i = tid + SORT_BLOCK;
                int partner = i ^ j;
                if (partner > i) {
                    int global_i = base + i;
                    bool asc = ((global_i & k) == 0);
                    if ((tile[i] > tile[partner]) == asc) {
                        int tmp = tile[i]; tile[i] = tile[partner]; tile[partner] = tmp;
                    }
                }
            }
            __syncthreads();
        }
    }

    /* 把結果寫回去 */
    if (idx0 < N) d_data[idx0] = tile[tid];
    if (idx1 < N) d_data[idx1] = tile[tid + SORT_BLOCK];
}

/* Bitonic Sort的第二步kernel函式: 將tile倆倆合併 */
__global__ void bitonicGlobalStepKernel(int * __restrict__ d_data, int N, int k, int j) {
    int idx = blockIdx.x * SORT_BLOCK + threadIdx.x;
    if (idx >= N / 2) return;

    int i       = idx;
    int ij      = i & (j - 1);
    int lo      = (i - ij) * 2 + ij;
    int hi      = lo ^ j;

    if (hi >= N) return;

    bool asc = ((lo & k) == 0);
    if ((d_data[lo] > d_data[hi]) == asc) {
        int tmp    = d_data[lo];
        d_data[lo] = d_data[hi];
        d_data[hi] = tmp;
    }
}

static int nextPow2(int n)
{
    int p = 1;
    while (p < n) p <<= 1;
    return p;
}

/* BitonicSort實作 */
static void
launchBitonicSort(int *d_data, int N)
{
    const int TILE = 2 * SORT_BLOCK;

    /* 在shared memory中進行排序 */
    int numTiles = (N + TILE - 1) / TILE;
    bitonicLocalSortKernel<<<numTiles, SORT_BLOCK, TILE * sizeof(int)>>>(d_data, N);

    /* 將各個排序完的tile進行合併 */
    int Np = nextPow2(N);
    for (int k = TILE * 2; k <= Np; k <<= 1) {
        for (int j = k >> 1; j >= 1; j >>= 1) {
            if (j >= SORT_BLOCK) {
                int numPairs  = Np / 2;
                int numBlocks = (numPairs + SORT_BLOCK - 1) / SORT_BLOCK;
                bitonicGlobalStepKernel<<<numBlocks, SORT_BLOCK>>>(d_data, Np, k, j);
            } else {
                bitonicGlobalStepKernel<<<(Np / 2 + SORT_BLOCK - 1) / SORT_BLOCK, SORT_BLOCK>>>(d_data, Np, k, j);
            }
        }
    }
    cudaDeviceSynchronize();
}


int main(int argc, char *argv[])
{
    /* 使用者輸入 */
    const char *inputFile  = NULL;
    const char *outputFile = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-i") == 0 && i + 1 < argc) inputFile  = argv[++i];
        else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) outputFile = argv[++i];
    }

    if (!inputFile || !outputFile) {
        fprintf(stderr, "Usage: B1229026_final -i input_filename -o output_filename\n");
        return 1;
    }

    /* 計時開始 */
    struct timespec t_start, t_end;
    clock_gettime(CLOCK_MONOTONIC, &t_start);

    /* 讀檔：用 fread 一次讀進原始文字，再手動解析成整數 */
    FILE *fin = fopen(inputFile, "rb");
    if (!fin) {
        perror("Error: unable to open input file");
        return 1;
    }

    /* 取得檔案大小 */
    fseek(fin, 0, SEEK_END);
    long fileSize = ftell(fin);
    rewind(fin);

    /* 一次讀入整個檔案到暫存 buffer */
    char *fbuf = (char *)malloc(fileSize + 1);
    if (!fbuf) {
        fprintf(stderr, "Error: unable to allocate file buffer\n");
        fclose(fin);
        return 1;
    }
    if ((long)fread(fbuf, 1, fileSize, fin) != fileSize) {
        fprintf(stderr, "Error: fread failed\n");
        free(fbuf); fclose(fin);
        return 1;
    }
    fclose(fin);
    fbuf[fileSize] = '\0';

    /* 先數行數（即 N），再一次解析所有整數 */
    int N = 0;
    for (long k = 0; k < fileSize; k++)
        if (fbuf[k] == '\n') N++;

    if (N == 0 || N % 1000 != 0) {
        fprintf(stderr, "Error: N=%d is not a positive multiple of 1000\n", N);
        free(fbuf);
        return 1;
    }

    int *h_data = (int *)malloc(N * sizeof(int));
    if (!h_data) {
        fprintf(stderr, "Error: unable to allocate host memory\n");
        free(fbuf);
        return 1;
    }

    /* 手動解析：跳過空白，讀取數字（含負號） */
    const char *p = fbuf;
    for (int i = 0; i < N; i++) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        int sign = 1;
        if (*p == '-') { sign = -1; p++; }
        int val = 0;
        while (*p >= '0' && *p <= '9') { val = val * 10 + (*p - '0'); p++; }
        h_data[i] = sign * val;
    }
    free(fbuf);

    /* 配置device記憶體 */
    int  groupSize = N / NUM_GROUPS;

    int  Np        = nextPow2(N);

    int *d_data  = NULL;
    int *d_max   = NULL;
    int *d_diff  = NULL;

    if (cudaMalloc(&d_data, N    * sizeof(int)) != cudaSuccess ||
        cudaMalloc(&d_max,  NUM_GROUPS * sizeof(int)) != cudaSuccess ||
        cudaMalloc(&d_diff, Np   * sizeof(int)) != cudaSuccess) {
        fprintf(stderr, "Error: unable to allocate device memory\n");
        return 1;
    }

    cudaMemcpy(d_data, h_data, N * sizeof(int), cudaMemcpyHostToDevice);

    /* Kernel 1: 找出最大值 */
    groupMaxKernel<<<NUM_GROUPS, BLOCK_SIZE, BLOCK_SIZE * sizeof(int)>>>(d_data, d_max, groupSize);

    /* Kernel 2: 計算差值 */
    int diffBlocks = (N + BLOCK_SIZE - 1) / BLOCK_SIZE;
    computeDiffKernel<<<diffBlocks, BLOCK_SIZE>>>(d_data, d_max, d_diff, N, groupSize);

    /* 用INT_MAX把d_diff陣列填滿 */
    cudaMemset(d_diff + N, 0x7F, (Np - N) * sizeof(int));

    /* 進行Bitonic Sort */
    launchBitonicSort(d_diff, Np);

    /* 把結果寫回host */
    cudaMemcpy(h_data, d_diff, N * sizeof(int), cudaMemcpyDeviceToHost);

    /* 寫檔：先把所有數字轉成文字放進 buffer，再用 fwrite 一次寫出 */
    /* 每個 int 最多 11 字元（含負號）+ 1 個換行 = 12 bytes */
    char *wbuf = (char *)malloc((long)N * 12);
    if (!wbuf) {
        fprintf(stderr, "Error: unable to allocate write buffer\n");
        return 1;
    }

    char *wp = wbuf;
    for (int i = 0; i < N; i++) {
        int v = h_data[i];
        if (v < 0) { *wp++ = '-'; v = -v; }
        char tmp[12]; int len = 0;
        if (v == 0) { tmp[len++] = '0'; }
        else { while (v > 0) { tmp[len++] = '0' + v % 10; v /= 10; } }
        for (int j = len - 1; j >= 0; j--) *wp++ = tmp[j];
        *wp++ = '\n';
    }

    FILE *fout = fopen(outputFile, "wb");
    if (!fout) {
        perror("Error: unable to open output file");
        free(wbuf);
        return 1;
    }
    fwrite(wbuf, 1, wp - wbuf, fout);
    fclose(fout);
    free(wbuf);

    /* 計時結束 */
    clock_gettime(CLOCK_MONOTONIC, &t_end);
    double elapsed = (t_end.tv_sec  - t_start.tv_sec) + (t_end.tv_nsec - t_start.tv_nsec) * 1e-9;
    printf("Execution time: %.6f seconds\n", elapsed);

    cudaFree(d_data);
    cudaFree(d_max);
    cudaFree(d_diff);
    if (cudaFreeHost(h_data) != cudaSuccess) free(h_data);

    return 0;
}