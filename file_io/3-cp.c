#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "main.h"

#define BUF_SIZE 1024

/**
 * close_fd - closes a file descriptor and exits on failure
 * @fd: the file descriptor to close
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
 * error_exit - prints an error message, closes the fds and exits
 * @msg: the error message format
 * @name: the file name to print in the message
 * @fd_from: the source file descriptor
 * @fd_to: the destination file descriptor
 * @code: the exit code
 */
void error_exit(char *msg, char *name, int fd_from, int fd_to, int code)
{
	dprintf(STDERR_FILENO, msg, name);
	if (fd_from != -1)
		close_fd(fd_from);
	if (fd_to != -1)
		close_fd(fd_to);
	exit(code);
}

/**
 * copy_content - copies everything from one fd to another, 1024 bytes
 * at a time
 * @fd_from: the source file descriptor
 * @fd_to: the destination file descriptor
 * @file_from: the source file name
 * @file_to: the destination file name
 */
void copy_content(int fd_from, int fd_to, char *file_from, char *file_to)
{
	ssize_t r, w;
	char buf[BUF_SIZE];

	while ((r = read(fd_from, buf, BUF_SIZE)) > 0)
	{
		w = write(fd_to, buf, r);
		if (w == -1 || w != r)
			error_exit("Error: Can't write to %s\n", file_to,
				   fd_from, fd_to, 99);
	}
	if (r == -1)
		error_exit("Error: Can't read from file %s\n", file_from,
			   fd_from, fd_to, 98);
}

/**
 * main - copies the content of a file to another file
 * @argc: the number of arguments
 * @argv: the arguments
 *
 * Return: 0 on success, exits with 97, 98, 99 or 100 on failure
 */
int main(int argc, char *argv[])
{
	int fd_from, fd_to;

	if (argc != 3)
	{
		dprintf(STDERR_FILENO, "Usage: cp file_from file_to\n");
		exit(97);
	}
	fd_from = open(argv[1], O_RDONLY);
	if (fd_from == -1)
		error_exit("Error: Can't read from file %s\n", argv[1], -1, -1, 98);
	fd_to = open(argv[2], O_CREAT | O_WRONLY | O_TRUNC, 0664);
	if (fd_to == -1)
		error_exit("Error: Can't write to %s\n", argv[2], fd_from, -1, 99);
	copy_content(fd_from, fd_to, argv[1], argv[2]);
	close_fd(fd_from);
	close_fd(fd_to);
	return (0);
}
