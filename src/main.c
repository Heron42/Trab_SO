#include "input.h"

int main(int argc, char **argv)
{
	Config config = {0};
	int result;
	int destroy_result;

	if (argc != 2) {
		return 1;
	}

	result = input_load(argv[1], &config);
	destroy_result = input_destroy(&config);
	return result == 0 && destroy_result == 0 ? 0 : 1;
}
