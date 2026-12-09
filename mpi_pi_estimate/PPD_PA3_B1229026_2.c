#include <stdio.h>
#include <omp.h>

#define THREADS 4
#define TOTAL_N 100000000

int main() {
	double start, end, sum = 0;

	start = omp_get_wtime();
	#pragma omp parallel num_threads(THREADS)
	{
		double my_sum = 0, factor = 1;
		#pragma omp for schedule(static, 2)
		for (int k = 0; k < TOTAL_N; k++) {
			my_sum += factor / (2 * k + 1);
			factor = -factor;
		}

		my_sum*= 4;
		#pragma omp critical
		sum += my_sum;
	}
	end = omp_get_wtime();

	printf("Final estimated output with n=%d: %.14f\n", TOTAL_N, sum);
	printf("Execution time: %fs\n", end - start);

	return 0;
}
