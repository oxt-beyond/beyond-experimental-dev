#include "prefix.h"
#include "textlayout.h"
#define MCMin(a, b) ((a) < (b) ? (a) : (b))
void MCTextLayoutSortClusters(uint16_t *x_clusters, uint32_t p_char_count)
{
	if (p_char_count == 0)
		return;

	// A cluster starts no later than any of those that have to come behind it
	if (x_clusters[p_char_count - 1] >= x_clusters[0])
	{
		for(uint32_t i = p_char_count - 1; i > 0; i--)
			x_clusters[i - 1] = MCMin(x_clusters[i - 1], x_clusters[i]);
		for(uint32_t i = p_char_count; i > 0; i--)
			if (x_clusters[i - 1] == x_clusters[0])
				x_clusters[i - 1] = 0;
	}
	else
	{
		for(uint32_t i = 1; i < p_char_count; i++)
			x_clusters[i] = MCMin(x_clusters[i], x_clusters[i - 1]);
		for(uint32_t i = 0; i < p_char_count; i++)
			if (x_clusters[i] == x_clusters[p_char_count - 1])
				x_clusters[i] = 0;
	}
}

