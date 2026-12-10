#include <stdlib.h>
#include <string.h>
#include "session.h"

/*
 * Ownership rules:
 * - A session owns its id and its data buffer (both are private copies).
 * - session_destroy() frees exactly what the session allocated.
 */

session_t *session_create(const char *id, unsigned int uid,
			  const unsigned char *data, size_t data_len)
{
	session_t *s;

	if (!id)
		return NULL;
	if (data_len > 0 && !data)
		return NULL;

	s = (session_t *)malloc(sizeof(*s));
	if (!s)
		return NULL;

	s->uid = uid;
	s->data = NULL;
	s->data_len = 0;

	/* Own a private copy of the id: the caller's buffer may disappear. */
	s->id = (char *)malloc(strlen(id) + 1);
	if (!s->id) {
		free(s);
		return NULL;
	}
	strcpy(s->id, id);

	if (data_len > 0) {
		s->data = (unsigned char *)malloc(data_len);
		if (!s->data) {
			free(s->id);
			free(s);
			return NULL;
		}
		memcpy(s->data, data, data_len);
		s->data_len = data_len;
	}

	return s;
}

int session_set_data(session_t *s, const unsigned char *data, size_t data_len)
{
	unsigned char *tmp;

	if (!s)
		return 0;

	if (data_len == 0) {
		free(s->data);
		s->data = NULL;
		s->data_len = 0;
		return 1;
	}

	if (!data)
		return 0;

	/*
	 * Build the new buffer first: if allocation fails, the session is left
	 * untouched. A fresh buffer also stays correct if data overlaps the
	 * old buffer.
	 */
	tmp = (unsigned char *)malloc(data_len);
	if (!tmp)
		return 0;

	memcpy(tmp, data, data_len);
	free(s->data);
	s->data = tmp;
	s->data_len = data_len;
	return 1;
}

void session_destroy(session_t *s)
{
	if (!s)
		return;

	free(s->id);
	free(s->data);
	free(s);
}
