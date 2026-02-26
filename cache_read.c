#include <stdio.h> //for fopen
#include <stdlib.h> //for exit, atoi, malloc and friends, strtol

//Reading from file
#define BUFFER_SIZE 128
#define LINES 64

//Direct Mapping
#define TAGMASK_DM 0xfffffc00
#define SETMASK_DM 0x000003f0
#define TAGSHIFT_DM 10

//2-way set-associative
#define TAGMASK_2SA 0xfffffe00
#define SETMASK_2SA 0x000001f0
#define TAGSHIFT_2SA 9

//4-way set-associative
#define TAGMASK_4SA 0xffffff00
#define SETMASK_4SA 0x000000f0
#define TAGSHIFT_4SA 8

//fully associative
#define TAGMASK_FA 0xfffffff0
#define SETMASK_FA 0x00000000

//Universal shift
#define SETSHIFT 4 

//Logging
#define HIT 0
#define COLD_MISS 1
#define TAG_MISS 2

//Metadata for cache information
struct Metadata
{
  bool valid;
  int tag;
  int last_used;
  int rank; //Lowest Rank --> LRU
}__attribute__((packed));

//Payload information from address
struct Payload
{
  int tag;
  int set;
}; 

//Global for printing
char verbose;

//Hit or miss vars
int hits;
int misses;


//Prints out message for a hit or a miss
// 0 --> Hit
// 1 --> Miss (Cold miss)
// 2 --> Miss (Valid but not correct tag)
void hit_miss(unsigned char reason, int address_id, int line_num)
{
  switch(reason)
  {
    case 0:
      printf("\nFound in line --> 0x%x! | Hit! | Updating last used to be --> %d\n", line_num, address_id);
      break;

    case 1:
      printf("\nMiss! Found empty line on --> 0x%x | This is the first time touching this line/set! | Updating last used to be --> %d\n", line_num, address_id);
      break;

    case 2:
      printf("\nMiss! There was a tag mismatch! I will updated the tag! Updating last used to be --> %d\n", address_id);
      break;

    default:
      printf("\n ERROR! Undefined reason! \n");
      break;
  }
}


void update_ranking(struct Metadata cache_map[LINES/2][2], int size, int mru, int set)
{
  //Fetch the value of mru
  struct Metadata *mru_take = &cache_map[set][mru];
  int past_val = mru_take->rank;

  for (int i = 0; i < size; i++)
  {
    struct Metadata *current_line = &cache_map[set][i];
    
    if (i == mru) continue;

    //Only update if the current val is greater than past_val, since mru will now be the highest rank
    if (past_val < current_line->rank)
    {
      current_line->rank--;
    }
  }
}

void update_ranking_4(struct Metadata cache_map[LINES/4][4], int size, int mru, int set)
{
  //Fetch the value of mru
  struct Metadata *mru_take = &cache_map[set][mru];
  int past_val = mru_take->rank;

  for (int i = 0; i < size; i++)
  {
    struct Metadata *current_line = &cache_map[set][i];
    
    if (i == mru) continue;

    //Only update if the current val is greater than past_val, since mru will now be the highest rank
    if (past_val < current_line->rank)
    {
      current_line->rank--;
    }
  }
}

void update_ranking_64(struct Metadata cache_map[LINES], int size, int mru)
{
  //Fetch the value of mru
  struct Metadata *mru_take = &cache_map[mru];
  int past_val = mru_take->rank;

  for (int i = 0; i < size; i++)
  {
    struct Metadata *current_line = &cache_map[i];
    
    if (i == mru) continue;

    //Only update if the current val is greater than past_val, since mru will now be the highest rank
    if (past_val < current_line->rank)
    {
      current_line->rank--;
    }
  }
}

void process_dm(struct Payload *info, int address_id, struct Metadata direct_mapped[LINES][1])
{
  if (verbose)
  {
    printf("State of set 0x%x: \n", info->set); 
    struct Metadata *acquire_line = &direct_mapped[info->set][0];
    printf("Line: 0x%x | Valid bit -> %d | Tag value -> 0x%x | last_touched = %x | current_rank -> 0x%x \n", 0, acquire_line->valid, acquire_line->tag, acquire_line->last_used, acquire_line->rank);
  }

  struct Metadata *acquire_line = &direct_mapped[info->set][0];

  if (!acquire_line->valid)
  {
    hit_miss(COLD_MISS, address_id, 0);
    acquire_line->valid = true;
    acquire_line->tag = info->tag;
    misses++;
  }
  else if (acquire_line->tag != info->tag)
  {
    hit_miss(TAG_MISS, address_id, 0);
    acquire_line->tag = info->tag;
    misses++;
  }
  else 
  {
    hit_miss(HIT, address_id, 0);
    hits++;
  }

  acquire_line->last_used = address_id;

  if (verbose)
  {
    printf("Setting the last used to --> %d \n", acquire_line->last_used);
  }
}

void process_2wsa(struct Payload *info, int address_id, struct Metadata two_way_associative[LINES/2][2])
{
  if (verbose)
  {
    printf("State of set 0x%x: \n", info->set);
  }

  //Set up the ranks for the current row
  for (int i = 0; i < 2; i++)
  {
    struct Metadata *acquire_line = &two_way_associative[info->set][i];

    //If cache is already set up, I wont set up default again
    if (!two_way_associative[info->set][0].valid) acquire_line->rank = i; //Set up the rank
    
    if (verbose)
    {
      printf("Line: 0x%x | Valid bit -> %d | Tag value -> 0x%x | last_touched = %x | current_rank -> 0x%x \n", i, acquire_line->valid, acquire_line->tag, acquire_line->last_used, acquire_line->rank);
    }
  }

  for (int i = 0; i < 2; i++)
  {
    //Get the current struct to see its contents
    struct Metadata *acquire_line = &two_way_associative[info->set][i];

    if (!acquire_line->valid)
    {
      hit_miss(COLD_MISS, address_id, i);
      acquire_line->valid = true;
      acquire_line->tag = info->tag;
      acquire_line->last_used = address_id;
      update_ranking(two_way_associative, 2, i, info->set);
      acquire_line->rank = 1;

      misses++;
      return;
    }

    else if (acquire_line->tag == info->tag)
    {
      hit_miss(HIT, address_id, i);
      acquire_line->last_used = address_id;
      update_ranking(two_way_associative, 2, i, info->set);
      acquire_line->rank = 1;

      hits++;
      return;
    }

  }

  //If we can't find anything than we have to evict  

  if (verbose)
  { 
    printf("Miss! | Cache if full ===> Time to evict a line! | ");
  }

  for (int i = 0; i < 2; i++)
  {
    struct Metadata *find_lru = &two_way_associative[info->set][i];

    if (find_lru->rank == 0)
    {
      if (verbose)
      {
        printf("Evicting line --> 0x%x | Last touch is now --> %d | \n", i, address_id);
      }

      find_lru->tag = info->tag;
      find_lru->last_used = address_id;
      update_ranking(two_way_associative, 2, i, info->set);
      find_lru->rank = 1;

      misses++;
      return;
    }
  }
}

void process_4wsa(struct Payload *info, int address_id, struct Metadata four_way_associative[LINES/4][4])
{
  if (verbose)
  {
    printf("State of set 0x%x: \n", info->set);
  }

  //Set up the ranks for the current row
  for (int i = 0; i < 4; i++)
  {
    struct Metadata *acquire_line = &four_way_associative[info->set][i];

    //If cache is already set up, I wont set up default again
    if (!four_way_associative[info->set][0].valid) acquire_line->rank = i; //Set up the rank
    
    if (verbose)
    {
      printf("Line: 0x%x | Valid bit -> %d | Tag value -> 0x%x | last_touched = %x | current_rank -> 0x%x \n", i, acquire_line->valid, acquire_line->tag, acquire_line->last_used, acquire_line->rank);
    }
  }

  for (int i = 0; i < 4; i++)
  {
    //Get the current struct to see its contents
    struct Metadata *acquire_line = &four_way_associative[info->set][i];

    if (!acquire_line->valid)
    {
      hit_miss(COLD_MISS, address_id, i);
      acquire_line->valid = true;
      acquire_line->tag = info->tag;
      acquire_line->last_used = address_id;
      update_ranking_4(four_way_associative, 4, i, info->set);
      acquire_line->rank = 3;

      misses++;
      return;
    }

    else if (acquire_line->tag == info->tag)
    {
      hit_miss(HIT, address_id, i);
      acquire_line->last_used = address_id;
      update_ranking_4(four_way_associative, 4, i, info->set);
      acquire_line->rank = 3;

      hits++;
      return;
    }
  }
  //If we can't find anything than we have to evict
  
  if (verbose)
  {
    printf("Miss! | Cache if full ===> Time to evict a line! | ");
  } 

  for (int i = 0; i < 4; i++)
  {
    struct Metadata *find_lru = &four_way_associative[info->set][i];

    if (find_lru->rank == 0)
    {
      if (verbose)
      {
        printf("Evicting line --> 0x%x | Last touch is now -> %d | ", i, address_id);
      }

      find_lru->tag = info->tag;
      find_lru->last_used = address_id;
      update_ranking_4(four_way_associative, 4, i, info->set);
      find_lru->rank = 3;

      misses++;
      return;
    }
  }
}

void process_fa(struct Payload *info, int address_id, struct Metadata fully_associative[LINES])
{
  if (verbose)
  {
    printf("Current state of set 0x%x: \n", info->set);
  }
  //Set up the ranks for the current row
  for (int i = 0; i < LINES; i++)
  {
    struct Metadata *acquire_line = &fully_associative[i];

    //If cache is already set up, I wont set up default again
    if (!fully_associative[0].valid) acquire_line->rank = i; //Set up the rank
    if (verbose)
    {
      printf("Line: 0x%x | Valid bit -> %d | Tag value -> 0x%x | last_touched = %x | current_rank -> 0x%x \n", i, acquire_line->valid, acquire_line->tag, acquire_line->last_used, acquire_line->rank);
    }
  }

  for (int i = 0; i < LINES; i++)
    {
      //Get the current struct to see its contents
      struct Metadata *acquire_line = &fully_associative[i];

      if (!acquire_line->valid)
      {
        hit_miss(COLD_MISS, address_id, i);
        acquire_line->valid = true;
        acquire_line->tag = info->tag;
        acquire_line->last_used = address_id;
      
        update_ranking_64(fully_associative, LINES, i);
        acquire_line->rank = 63;

        misses++;

        return;
      }

      else if (acquire_line->tag == info->tag)
      {
        hit_miss(HIT, address_id, i);
        acquire_line->last_used = address_id;
        update_ranking_64(fully_associative, LINES, i);
        acquire_line->rank = 63;
        
        hits++;

        return;
      }
    }

  //If we can't find anything than we have to evict
  if (verbose)
  {
    printf("Miss! | Cache if full ===> Time to evict a line! | ");
  }

  for (int i = 0; i < LINES; i++)
  {
    struct Metadata *find_lru = &fully_associative[i];

    if (find_lru->rank == 0)
    {
      if (verbose)
      {
        printf("Evicting line --> 0x%x | Last touch is now -> %d | ", i, address_id);
      }

      find_lru->tag = info->tag;
      find_lru->last_used = address_id;
      update_ranking_64(fully_associative, LINES, i);
      find_lru->rank = 63;

      misses++;
      return;
    }
  }
  
}


struct Payload *payload_extract(char *address, char cache_op)
{
  struct Payload *info_extract = calloc(1, sizeof(struct Payload));

  if (info_extract == NULL)
  {
    perror("The calloced memory in payload_extract failed! \n");
    return NULL;
  }

  long normalize_address = strtol(address, NULL, 16);
  
  //Chop up the info we need
  // 0 -> Direct Mapped
  // 1 -> 2-way set-associative
  // 2 -> 4-way set-associative
  // 3 -> fully associative
  switch (cache_op)
  {
    case 0:
      info_extract->tag = (normalize_address & TAGMASK_DM) >> TAGSHIFT_DM;
      info_extract->set = (normalize_address & SETMASK_DM) >> SETSHIFT; 
      break;

    case 1:
      info_extract->tag = (normalize_address & TAGMASK_2SA) >> TAGSHIFT_2SA;
      info_extract->set = (normalize_address & SETMASK_2SA) >> SETSHIFT;
      break;

    case 2:
      info_extract->tag = (normalize_address & TAGMASK_4SA) >> TAGSHIFT_4SA;
      info_extract->set = (normalize_address & SETMASK_4SA) >> SETSHIFT; 
      break;

    case 3:
      info_extract->tag = (normalize_address & TAGMASK_FA) >> SETSHIFT;
      info_extract->set = (normalize_address & SETMASK_FA); //It's zero anyway 
      break;

    default:
        printf("Error! The cache approach is wrong! \n");
  }

  if (verbose)
  {
    printf("This is the value of the address --> 0x%lx \n", normalize_address);
    printf("| This is the tag --> 0x%x <++> This is the set --> 0x%x |\n", info_extract->tag, info_extract->set);
  }

  return info_extract;
}


int main (int argc, char **argv)
{
  if (argc < 2)
  {
    perror("File name not passed in! \n");
    printf("Error! Format for input --> ./a.out [filepath] [verbose] [cache approach] \n");
    exit(-1);
  }

  //To get the file name
  char *filepath = argv[1];

  //For printing options
  char option = atoi(argv[2]);
  verbose = option;

  //For cache approach
  char cache_op = atoi(argv[3]);

  printf("Current Verbose setting --> %d\n", verbose);
  switch (cache_op)
  {
    case 0:
      printf("mode = direct mapped\n");
      printf("64 blocks, 16 bytes in block; 64 sets, 1 line per set \n");
      break;

    case 1:
      printf("mode = 2-way set associative \n");
      printf("64 blocks, 16 bytes in block; 32 sets, 2 lines per set \n");
      break;

    case 2:
      printf("mode = 4-way set associative \n");
      printf("64 blocks, 16 bytes in block; 16 sets, 4 lines per set \n");
      break;
      
    case 3:
      printf("mode = fully associative\n");
      printf("64 blocks, 16 bytes in block; 1 sets, 64 lines per set \n");
      break;

    default:
      printf("Invalid cache_op was entered! \n");
  }


  FILE *cache = fopen(filepath, "r");
  if (cache == NULL)
  {
    perror("Error opening file cache \n");
    exit(-1);
  }

  //Cache behavior setup
  struct Metadata direct_mapped[LINES][1] = {0}; //64 sets -> 1 line
  struct Metadata two_way_associative[LINES/2][2] = {0}; // 32 sets -> 2 lines
  struct Metadata four_way_associative[LINES/4][4] = {0}; // 16 sets -> 4 lines
  struct Metadata fully_associative[LINES] = {0}; // 1 set --> 64  lines
  
  int address_id = 0;
  char storage[BUFFER_SIZE];
  storage[127] = '\0';

  while (fgets(storage, sizeof(storage), cache))
  {
    printf("\n<-----------------------------------------------------------------------------> \n");
    address_id++;

    //Skip over D or I (since it's not needed)
    char *address = storage + 2;

    struct Payload *info = payload_extract(address, cache_op);
    
    if (info == NULL)
    {
      perror("Info is NULL! Please check for error in payload_extract! \n");
      exit(-1);
    }

    switch (cache_op)
    {
      case 0:
        process_dm(info, address_id, direct_mapped);
        break;

      case 1:
        process_2wsa(info, address_id, two_way_associative);
        break;

      case 2:
        process_4wsa(info, address_id, four_way_associative);
        break;
        
      case 3:
        process_fa(info, address_id, fully_associative);
        break;

      default:
        printf("Invalid cache_op was entered! \n");
    }

    //clean up
    free(info);
  }

  // close the file 
  fclose(cache);

  printf(" \n|=============================================================================| \n");
  printf("|=============================================================================| \n");
  printf("Hits: %d; misses: %d; addresses: %d \n", hits, misses, address_id);
  printf("Hit rate: %f | Miss Rate: %f \n", (double)hits/address_id, (double) misses/address_id);
  return 0;
}
