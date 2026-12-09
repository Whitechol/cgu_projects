#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <time.h>

#define NUM_GROUPS 1000

void exchange(int *a, int *b) {
    int tmp = *a;
    *a = *b;
    *b = tmp;
}

void quickSort(int *nums, int left, int right) {  
    if(left >= right) return; //終止條件

    int l = left + 1;
    int r = right;
    int key = nums[left];

    while(1) {
     while(l <= right) {
      if(nums[l] > key) break;
      l++;
     }
     while(r>left) {
      if(nums[r] < key) break;
      r--;
     }
     if(l > r) break;
     exchange(&nums[l], &nums[r]); 
    }
    exchange(&nums[left], &nums[r]);

    quickSort(nums, left, r-1);
    quickSort(nums, r+1, right);
}

void setMaxDiff(int *data, int N) {
    int group_size = N / NUM_GROUPS;

    for (int i = 0; i < N; i+= group_size) {
        int max = INT_MIN;

        for (int j = i; j < i + group_size; j++) {
            if (data[j] > max) max = data[j];
        }

        for (int j = i; j < i + group_size; j++) data[j] = max - data[j];
    }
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
        fprintf(stderr, "Usage: B1229026_final_cpu -i input_filename -o output_filename\n");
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

    int *data = NULL;
    data = (int *)malloc(N * sizeof(int));

    if (data == NULL) {
        fprintf(stderr, "Error: unable to allocate memory\n");
        fclose(fin);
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
        data[i] = sign * val;
    }
    free(fbuf);

    /* 1000為一組的最大值差距 */
    setMaxDiff(data, N);

    /* Quick Sort */
    quickSort(data, 0, N-1);

    /* 寫檔：先把所有數字轉成文字放進 buffer，再用 fwrite 一次寫出 */
    /* 每個 int 最多 11 字元（含負號）+ 1 個換行 = 12 bytes */
    char *wbuf = (char *)malloc((long)N * 12);
    if (!wbuf) {
        fprintf(stderr, "Error: unable to allocate write buffer\n");
        return 1;
    }

    char *wp = wbuf;
    for (int i = 0; i < N; i++) {
        int v = data[i];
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

    free(data);

    return 0;
}