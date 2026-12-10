#include "hash_tables.h"

/**
 * update_value - updates the value of an existing key in a list
 * @node: head of the list
 * @key: the key to look for
 * @value: the new (already duplicated) value
 *
 * Return: 1 if the key was found and updated, otherwise 0
 */
static int update_value(hash_node_t *node, const char *key, char *value)
{
	while (node != NULL)
	{
		if (strcmp(node->key, key) == 0)
		{
			free(node->value);
			node->value = value;
			return (1);
		}
		node = node->next;
	}

	return (0);
}

/**
 * hash_table_set - adds or updates an element in a hash table
 * @ht: the hash table
 * @key: the key (cannot be an empty string)
 * @value: the value associated with the key (will be duplicated)
 *
 * Return: 1 on success, 0 otherwise
 */
int hash_table_set(hash_table_t *ht, const char *key, const char *value)
{
	unsigned long int index;
	hash_node_t *new_node;
	char *value_copy;

	if (ht == NULL || ht->array == NULL || ht->size == 0 ||
	    key == NULL || key[0] == '\0' || value == NULL)
		return (0);

	value_copy = strdup(value);
	if (value_copy == NULL)
		return (0);

	index = key_index((const unsigned char *)key, ht->size);
	if (update_value(ht->array[index], key, value_copy))
		return (1);

	new_node = malloc(sizeof(hash_node_t));
	if (new_node == NULL)
	{
		free(value_copy);
		return (0);
	}

	new_node->key = strdup(key);
	if (new_node->key == NULL)
	{
		free(value_copy);
		free(new_node);
		return (0);
	}

	new_node->value = value_copy;
	new_node->next = ht->array[index];
	ht->array[index] = new_node;

	return (1);
}
