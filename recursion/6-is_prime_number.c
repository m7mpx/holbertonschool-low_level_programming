#include "main.h"

int check_divisor(int n, int i);

/**
 * check_divisor - checks if n has a divisor from i up to its square root
 * @n: the number
 * @i: the current divisor
 *
 * Return: 1 if no divisor is found, 0 otherwise
 */
int check_divisor(int n, int i)
{
	if (i > n / i)
		return (1);
	if (n % i == 0)
		return (0);
	return (check_divisor(n, i + 1));
}

/**
 * is_prime_number - checks if a number is a prime number
 * @n: the number
 *
 * Return: 1 if n is prime, 0 otherwise
 */
int is_prime_number(int n)
{
	if (n < 2)
		return (0);
	return (check_divisor(n, 2));
}
