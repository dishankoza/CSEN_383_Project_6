#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <string.h>
#include <time.h>

#define BUF_SIZE 32
#define END_R 0
#define END_W 1
#define CHILDREN 5
#define DURATION 30

#define INSEC(MIN, SEC, USEC) ((60 * MIN) + SEC + (USEC / 1000000))

// Calculating the time difference
void timeDiff(
	const int *start_min, const int *second_start, const int *start_usec,
	const int *end_min, const int *second_end, const int *end_usec,
	int *min_diff, int *second_diff, int *diff_usec)
{
	
	long start_total = 0, end_total = 0, diff_total = 0;

	start_total += *start_min * 60 * 1000000;
	start_total += *second_start * 1000000;
	start_total += *start_usec;

	end_total += *end_min * 60 * 1000000;
	end_total += *second_end * 1000000;
	end_total += *end_usec;

	diff_total = end_total - start_total;
	
	*min_diff = diff_total / 60 / 1000000;
	diff_total -= *min_diff * 60 * 1000000;

	*second_diff = diff_total / 1000000;
	diff_total -= *second_diff * 1000000;

	*diff_usec = diff_total;
	diff_total -= *diff_usec;
}

int main(void)
{
	int c[CHILDREN][2] = {0};		
	int child_pids[CHILDREN] = {0}; 
	int pid, child_num = 0;

	for (int i = 0; i < CHILDREN; i++)
	{
		if (pipe(c[i]) == -1)
		{
			fprintf(stderr, "ERROR\n");
			return 1;
		}
	}

	// Create child processes
	while (child_num < CHILDREN)
	{
		pid = fork();
		if (pid == 0)
		{
			break;
		}
		else
		{
			child_pids[child_num] = pid; 
			child_num++;
		}
	}


	struct timeval tv, timeout;
	struct tm *today;
	int minimum, second, usecond;
	int diff_minimum, diff_second, diff_usecond;
	int timer = 0, counter = 0, wait_time, result, nread;
	char buffer[128]; 
	fd_set inputfds;  

	gettimeofday(&tv, NULL);
	today = localtime(&tv.tv_sec);
	minimum = today->tm_min;
	second = today->tm_sec;
	usecond = tv.tv_usec;


    // PARENT PROCESS
    if (pid > 0)
    {
        // Close write ends of pipes for all child processes
        for (int i = 0; i < CHILDREN; i++)
            close(c[i][END_W]);

        // Open the output file
        FILE *fd_out;
        fd_out = fopen("output.txt", "w");

        while (counter < CHILDREN)
        {
            counter = 0;
            timeout.tv_sec = 2;
            timeout.tv_usec = 500000;

            FD_ZERO(&inputfds); 

            for (int i = 0; i < CHILDREN; i++)
                FD_SET(c[i][END_R], &inputfds);

            // Wait for input from child processes or timeout.
            result = select(FD_SETSIZE, &inputfds, (fd_set *)0, (fd_set *)0, &timeout);

            switch (result)
            {
            case 0:
            {
                fprintf(stderr, "ERROR \r@");
                fflush(stderr);
            }
            case -1:
            { 
                perror("ERROR");
                exit(1);
            }
            default:
            { 
                for (int i = 0; i < CHILDREN; i++)
                {
                    if (FD_ISSET(c[i][END_R], &inputfds))
                    {
                        ioctl(c[i][END_R], FIONREAD, &nread); 
                        if (nread == 0)
                        {
                            counter++;
                        }
                        else
                        {
                            nread = read(c[i][END_R], buffer, nread);
                            buffer[nread] = '\0';

                            if (i == 0)
                            {
                                
                                fprintf(stdout, "%s", buffer);
                                fflush(stdout);
                            }

                            fprintf(fd_out, "%s", buffer);
                            fflush(fd_out);
                        }
                    }
                }
                break;
            }
            }
        }

        // Wait for all child processes to finish
        for (int i = 0; i < CHILDREN; i++)
            waitpid(child_pids[i], NULL, 0);

        fprintf(fd_out, "Parent Process Completed\n");
        fflush(fd_out); 
        fclose(fd_out);
    }


	else if ((pid == 0) && (child_num != 0))
	{
		// Generate a random seed based on the child number
		srand(child_num);
		for (int i = 0; i < child_num; i++)
			rand();
		sleep(rand() % 3);

	
		close(c[child_num][END_R]);

		while (timer < DURATION)
		{
			gettimeofday(&tv, NULL);
			today = localtime(&tv.tv_sec);

			// Calculate timestamp difference between the current time and a reference time
			timeDiff(
				&minimum, &second, &usecond,
				&(today->tm_min), &(today->tm_sec), (int *)&(tv.tv_usec),
				&diff_minimum, &diff_second, &diff_usecond);

			// Formatting the timestamp
			sprintf(buffer, "%02d:%02d.%03d: Child %d Message %d\n",
					diff_minimum,
					diff_second,
					diff_usecond / 1000,
					child_num, counter++);


			write(c[child_num][END_W], buffer, strlen(buffer) + 1);

			// Incrementing the clock
			wait_time = rand() % 3; // + 1;
			timer += wait_time;
			sleep(wait_time);
		}

	
		gettimeofday(&tv, NULL);
		today = localtime(&tv.tv_sec);

		// Calculating the timestamp
		timeDiff(
			&minimum, &second, &usecond,
			&(today->tm_min), &(today->tm_sec), (int *)&(tv.tv_usec),
			&diff_minimum, &diff_second, &diff_usecond);

		sprintf(buffer, "%02d:%02d.%03d: Child %d Process Completed\n",
				diff_minimum,
				diff_second,
				diff_usecond / 1000,
				child_num);


		write(c[child_num][END_W], buffer, strlen(buffer) + 1);



		close(c[child_num][END_W]);
	}
	// CHILD PROCESSES: READ STDIN
	else if ((pid == 0) && (child_num == 0))
	{
		int nread, prev_timer = 0;
		char buf_usr_in[64];

		close(c[child_num][END_R]);

		while (timer < DURATION)
		{
			timeout.tv_sec = DURATION - timer;
			timeout.tv_usec = 00000;

			FD_ZERO(&inputfds);				 
			FD_SET(STDIN_FILENO, &inputfds); 

			result = select(STDIN_FILENO + 1, &inputfds, (fd_set *)0, (fd_set *)0, &timeout);

			gettimeofday(&tv, NULL);
			today = localtime(&tv.tv_sec);

			switch (result)
			{
			case 0:
			{ // TIMEOUT WITHOUT INPUT.
				fprintf(stderr, "ERROR \r");
				fflush(stderr);
				timeDiff(
					&minimum, &second, &usecond,
					&(today->tm_min), &(today->tm_sec), (int *)&(tv.tv_usec),
					&diff_minimum, &diff_second, &diff_usecond);
				break;
			}
			case -1:
			{ 
				perror("ERROR");
				exit(1);
			}
			default:
			{ // Reading piped data from child procs
				if (FD_ISSET(STDIN_FILENO, &inputfds))
				{
					ioctl(STDIN_FILENO, FIONREAD, &nread); 
					if (nread == 0)
					{
						fprintf(stderr, "Process Completed\n");
						exit(0);
					}
					nread = read(STDIN_FILENO, buf_usr_in, nread);
					buf_usr_in[nread] = '\0';

					// Calculating the timestamp
					timeDiff(
						&minimum, &second, &usecond,
						&(today->tm_min), &(today->tm_sec), (int *)&(tv.tv_usec),
						&diff_minimum, &diff_second, &diff_usecond);

                    // Formatting the timestamp
                    sprintf(buffer, "%02d:%02d.%03d: Child %d Message %d: %s",
                            diff_minimum,
                            diff_second,
                            diff_usecond / 1000,
                            child_num, counter++, buf_usr_in);

                
                    write(c[child_num][END_W], buffer, strlen(buffer) + 1);
					
				}
			}
			}

			// Incrementing the clock
			timer += INSEC(diff_minimum, diff_second, diff_usecond) - prev_timer;
			prev_timer = INSEC(diff_minimum, diff_second, diff_usecond);
		}

		gettimeofday(&tv, NULL);
		today = localtime(&tv.tv_sec);


		timeDiff(
			&minimum, &second, &usecond,
			&(today->tm_min), &(today->tm_sec), (int *)&(tv.tv_usec),
			&diff_minimum, &diff_second, &diff_usecond);


		sprintf(buffer, "%02d:%02d.%03d: Child %d Process Completed\n",
				diff_minimum,
				diff_second,
				diff_usecond / 1000,
				child_num);

		// Writing message to the pipe
		write(c[child_num][END_W], buffer, strlen(buffer) + 1);

		// closing the write at the end of the pipe
		close(c[child_num][END_W]);
	}
	else
	{
		fprintf(stderr, "Error");
		return 1;
	}
	return 0;
}
