#include <mpi.h>
#include <stdio.h>

int main(int argc, char **argv) {
	MPI_Init(&argc, &argv);

	int myRank;
	double start_time, end_time;

	char scatter_buf[5][256];
	char gather_buf[5][256];

	char send_msg[256];
	char recv_msg[256];

	MPI_Comm_rank(MPI_COMM_WORLD, &myRank);

	if (myRank == 0) {
		for (int i = 0; i < 5; i++) sprintf(scatter_buf[i], "Hi rank %d, I’m Ken from Parallel Programming Design Course in 2026.", i);
	}
	
	start_time = MPI_Wtime();
	MPI_Scatter(scatter_buf, 256, MPI_CHAR, recv_msg, 256, MPI_CHAR, 0, MPI_COMM_WORLD);
	end_time = MPI_Wtime();

	if (myRank > 0 && myRank < 5) {
		printf("[MPI_Wtime(): %f] Rank %d got message from rank 0: %s\n", end_time - start_time, myRank, recv_msg);
	}
	
	sprintf(send_msg, "Rank %d received. Thank you.", myRank);

	start_time = MPI_Wtime();
	MPI_Gather(send_msg, 256, MPI_CHAR, gather_buf, 256, MPI_CHAR, 0, MPI_COMM_WORLD);
	end_time = MPI_Wtime();

	if (myRank == 0) {
		for (int i = 1; i < 5; i++) printf("[MPI_Wtime(): %f] Rank 0 got message from rank %d: %s\n", end_time - start_time, i, gather_buf[i]);
	}

	return MPI_Finalize();
}
