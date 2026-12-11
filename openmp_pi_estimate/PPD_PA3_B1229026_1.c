#include <stdio.h>
#include <omp.h>

#define THREADS 4
#define TOTAL_N 100000000

int main () {
	double start, end, sum = 0;
	
	start = omp_get_wtime();
	#pragma omp parallel num_threads(THREADS)
	{
		int local_n = TOTAL_N / THREADS;
		int remain = TOTAL_N % THREADS;
		int id = omp_get_thread_num();
		int begin = id * local_n + ((id < remain) ? id : remain);
		if (id < remain) local_n++;

		double my_sum = 0;
		double factor = (begin % 2 == 0) ? 1 : -1;
		for (int k = begin; k < begin + local_n; k++) {
			my_sum += factor / (2 * k + 1);
			factor = -factor;
		}
		my_sum*= 4;
		printf("Processor %d out of %d sum: %.14f\n", id, THREADS, my_sum);
		#pragma omp critical
		sum+= my_sum;
	}
	end = omp_get_wtime();

	printf("Final estimated output with n=%d: %.14f\n", TOTAL_N, sum);
	printf("Execution time: %fs\n", end - start);

	return 0;
}
