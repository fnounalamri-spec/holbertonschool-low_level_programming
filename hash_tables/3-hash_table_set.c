#include <stdlib.h>
#include <string.h>
#include "hash_tables.h"

/**
 * make_node - creates a new node, the key is duplicated
 * @key: the key
 * @val: the already duplicated value
 * @next: the node the new node points to
 *
 * Return: the new node, or NULL on failure
 */
static hash_node_t *make_node(const char *key, char *val, hash_node_t *next)
{
	hash_node_t *node;

	node = malloc(sizeof(hash_node_t));
	if (node == NULL)
		return (NULL);

	node->key = strdup(key);
	if (node->key == NULL)
	{
		free(node);
		return (NULL);
	}

	node->value = val;
	node->next = next;

	return (node);
}

/**
 * hash_table_set - adds or updates an element in a hash table
 * @ht: the hash table
 * @key: the key, it cannot be an empty string
 * @value: the value associated with the key, it is duplicated
 *
 * Return: 1 if it succeeded, 0 otherwise
 */
int hash_table_set(hash_table_t *ht, const char *key, const char *value)
{
	hash_node_t *node;
	unsigned long int idx;
	char *val;

	if (ht == NULL || ht->array == NULL || key == NULL || key[0] == '\0'
	    || value == NULL)
		return (0);

	val = strdup(value);
	if (val == NULL)
		return (0);

	idx = key_index((const unsigned char *)key, ht->size);
	for (node = ht->array[idx]; node != NULL; node = node->next)
	{
		if (strcmp(node->key, key) == 0)
		{
			free(node->value);
			node->value = val;
			return (1);
		}
	}

	node = make_node(key, val, ht->array[idx]);
	if (node == NULL)
	{
		free(val);
		return (0);
	}
	ht->array[idx] = node;

	return (1);
}
