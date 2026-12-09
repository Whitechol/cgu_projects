#include <mpi.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
        MPI_Init(&argc, &argv);

        int myRank;
	MPI_Request req1, req2;
        MPI_Status status;

        MPI_Comm_rank(MPI_COMM_WORLD, &myRank);

        if (myRank == 0) {
                double start_time[4];
                double end_time;

                for (int i = 1; i < 5; i++) {
                        char send_msg[256];
                        sprintf(send_msg, "Hi rank %d, I'm Ken from Parallel Programming Design Course in 2026\n", i);
                        start_time[i-1] = MPI_Wtime();
                        MPI_Isend(send_msg, strlen(send_msg) + 1, MPI_CHAR, i, 0, MPI_COMM_WORLD, &req1);
                }

                for (int i = 1; i < 5; i++) {
                        char recv_msg[256];
                        MPI_Irecv(recv_msg, 256, MPI_CHAR, MPI_ANY_SOURCE, 0, MPI_COMM_WORLD, &req2);

			MPI_Wait(&req2, &status);
                        end_time = MPI_Wtime();
                        printf("[MPI_Wtime():%f] Rank 0 got message from rank %d: %s\n", end_time - start_time[i-1], status.MPI_SOURCE, recv_msg);
                }
        }
        else if(myRank > 0 && myRank < 5) {
                char recv_msg[256];
                double start_time = MPI_Wtime();

                MPI_Irecv(recv_msg, 256, MPI_CHAR, 0, 0, MPI_COMM_WORLD, &req1);
                
		MPI_Wait(&req1, &status);
		double end_time = MPI_Wtime();
                printf("[MPI_Wtime():%f] Rank %d got message from rank 0: %s", end_time - start_time, myRank, recv_msg);

                char send_msg[256];
                sprintf(send_msg, "Rank %d received. Thank you.", myRank);
                MPI_Isend(send_msg, strlen(send_msg) + 1, MPI_CHAR, 0, 0, MPI_COMM_WORLD, &req2);
        }

        return MPI_Finalize();
}
