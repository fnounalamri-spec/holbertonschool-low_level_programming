#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

/**
 * close_fd - closes a file descriptor or exits with 100
 * @fd: file descriptor
 */
void close_fd(int fd)
{
	if (close(fd) == -1)
	{
		dprintf(STDERR_FILENO, "Error: Can't close fd %d\n", fd);
		exit(100);
	}
}

/**
 * fail - prints an error, closes descriptors and exits
 * @code: exit code
 * @name: file name for the message
 * @from: source file descriptor
 * @to: destination file descriptor
 */
void fail(int code, char *name, int from, int to)
{
	if (code == 98)
		dprintf(STDERR_FILENO, "Error: Can't read from file %s\n", name);
	else
		dprintf(STDERR_FILENO, "Error: Can't write to %s\n", name);
	if (from != -1)
		close(from);
	if (to != -1)
		close(to);
	exit(code);
}

/**
 * copy_file - copies from one descriptor to another
 * @from: source file descriptor
 * @to: destination file descriptor
 * @av: program arguments
 */
void copy_file(int from, int to, char **av)
{
	ssize_t rd, wr;
	char buf[1024];

	while ((rd = read(from, buf, 1024)) > 0)
	{
		wr = write(to, buf, rd);
		if (wr != rd)
			fail(99, av[2], from, to);
	}
	if (rd == -1)
		fail(98, av[1], from, to);
}

/**
 * main - copies the content of a file to another file
 * @ac: argument count
 * @av: argument vector
 *
 * Return: 0 on success
 */
int main(int ac, char **av)
{
	int from, to;

	if (ac != 3)
	{
		dprintf(STDERR_FILENO, "Usage: cp file_from file_to\n");
		exit(97);
	}
	from = open(av[1], O_RDONLY);
	if (from == -1)
		fail(98, av[1], -1, -1);
	to = open(av[2], O_CREAT | O_WRONLY | O_TRUNC, 0664);
	if (to == -1)
		fail(99, av[2], from, -1);
	copy_file(from, to, av);
	close_fd(from);
	close_fd(to);
	return (0);
}
