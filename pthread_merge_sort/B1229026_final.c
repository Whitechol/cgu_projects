#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>
#include <string.h>
#include <unistd.h>

// 定義最大資料量
#define MAX_SIZE 1000000

// 定義資料結構：同時存數值與字串
typedef struct {
    double value;
    char *str;
} Record;

// 傳遞給執行緒的參數結構
typedef struct {
    int thread_id;
    int left;
    int right;
    Record *array;
} ThreadArgs;

// --- 輔助函式：複製字串 ---
char *my_strdup(const char *s) {
    char *d = malloc(strlen(s) + 1);
    if (d == NULL) return NULL;
    strcpy(d, s);
    return d;
}

// --- Merge Sort 實作 ---

// 合併兩個已排序的子陣列
void merge(Record *arr, int l, int m, int r) {
    int i, j, k;
    int n1 = m - l + 1;
    int n2 = r - m;

    // 建立暫存陣列
    Record *L = (Record *)malloc(n1 * sizeof(Record));
    Record *R = (Record *)malloc(n2 * sizeof(Record));

    // 複製資料到暫存陣列
    for (i = 0; i < n1; i++)
        L[i] = arr[l + i];
    for (j = 0; j < n2; j++)
        R[j] = arr[m + 1 + j];

    // 合併暫存陣列
    i = 0; 
    j = 0; 
    k = l; 
    while (i < n1 && j < n2) {
        // 依據數值大小來排序
        if (L[i].value <= R[j].value) {
            arr[k] = L[i];
            i++;
        } else {
            arr[k] = R[j];
            j++;
        }
        k++;
    }

    // 複製剩餘元素
    while (i < n1) {
        arr[k] = L[i];
        i++;
        k++;
    }
    while (j < n2) {
        arr[k] = R[j];
        j++;
        k++;
    }

    // 釋放暫存陣列
    free(L);
    free(R);
}

// 遞迴的 Merge Sort 函式
void mergeSort(Record *arr, int l, int r) {
    if (l < r) {
        int m = l + (r - l) / 2;
        mergeSort(arr, l, m);
        mergeSort(arr, m + 1, r);
        merge(arr, l, m, r);
    }
}

// --- Pthread 執行緒函式 ---

void *thread_worker(void *arguments) {
    ThreadArgs *args = (ThreadArgs *)arguments;
    if (args->left < args->right) {
        mergeSort(args->array, args->left, args->right);
    }
    pthread_exit(NULL);
}

// --- 主程式 ---

int main(int argc, char *argv[]) {
    int num_threads = 1;
    char *input_filename = NULL;
    char *output_filename = NULL;
    int opt;

    // 1. 解析參數
    while ((opt = getopt(argc, argv, "n:i:o:")) != -1) {
        switch (opt) {
            case 'n': num_threads = atoi(optarg); break;
            case 'i': input_filename = optarg; break;
            case 'o': output_filename = optarg; break;
            default:
                fprintf(stderr, "Usage: %s -n num_of_threads -i input_filename -o output_filename\n", argv[0]);
                exit(EXIT_FAILURE);
        }
    }

    if (!input_filename || !output_filename || num_threads < 1) {
        fprintf(stderr, "Error: Missing arguments.\n");
        exit(EXIT_FAILURE);
    }

    // 2. 讀取檔案
    FILE *fin = fopen(input_filename, "r");
    if (!fin) {
        perror("Error opening input file");
        exit(EXIT_FAILURE);
    }

    // 配置 Record 陣列
    Record *data = (Record *)malloc(MAX_SIZE * sizeof(Record));
    int count = 0;
    char buffer[128];

    // 使用 fscanf 讀取字串
    while (count < MAX_SIZE && fscanf(fin, "%127s", buffer) != EOF) {
        data[count].str = my_strdup(buffer); // 複製原始字串
        data[count].value = atof(buffer);    // 轉換數值用於排序
        count++;
    }
    fclose(fin);

    if (count == 0) {
        FILE *fout = fopen(output_filename, "w");
        fclose(fout);
        free(data);
        return 0;
    }

    // --- 計時開始 ---
    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);

    // 3. 建立執行緒
    pthread_t threads[num_threads];
    ThreadArgs args[num_threads];
    int chunk_size = count / num_threads;
    int remainder = count % num_threads;
    int current_index = 0;
    int *boundaries = (int *)malloc((num_threads + 1) * sizeof(int));
    boundaries[0] = 0;

    for (int i = 0; i < num_threads; i++) {
        args[i].thread_id = i;
        args[i].array = data;
        args[i].left = current_index;
        int size = chunk_size + (i < remainder ? 1 : 0);
        args[i].right = current_index + size - 1;
        
        current_index += size;
        boundaries[i+1] = current_index;

        if (pthread_create(&threads[i], NULL, thread_worker, (void *)&args[i]) != 0) {
            perror("pthread_create failed");
            exit(EXIT_FAILURE);
        }
    }

    // 4. 等待並合併
    for (int i = 0; i < num_threads; i++) {
        pthread_join(threads[i], NULL);
    }

    if (num_threads > 1) {
        for (int i = 1; i < num_threads; i++) {
            merge(data, 0, boundaries[i] - 1, boundaries[i+1] - 1);
        }
    }

    // --- 計時結束 ---
    clock_gettime(CLOCK_MONOTONIC, &end);
    double time_taken = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;

    // 5. 輸出結果
    FILE *fout = fopen(output_filename, "w");
    if (!fout) {
        perror("Error opening output file");
        exit(EXIT_FAILURE);
    }

    for (int i = 0; i < count; i++) {
        fprintf(fout, "%s\n", data[i].str);
    }
    fclose(fout);

    printf("Execution time: %f seconds\n", time_taken);

    // 6. 釋放記憶體
    for (int i = 0; i < count; i++) {
        free(data[i].str);
    }
    free(data);
    free(boundaries);

    return 0;
}