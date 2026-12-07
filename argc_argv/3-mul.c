#include <stdlib.h>
#include <stdio.h>

/**
 * main - Multiplies two integers
 * @argc: number of arguments
 * @argv: an array of the arguments
 * Return: 0 or 1 if is an error
 */
int main(int argc, char *argv[])
{
	if (argc != 3)
	{
		printf("Error\n");
		return (1);
	}
	printf("%d\n", atoi(argv[1]) * atoi(argv[2]));
	return (0);
}
