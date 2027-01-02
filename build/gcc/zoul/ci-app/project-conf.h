#ifndef PROJECT_CONF_H_
#define PROJECT_CONF_H_

/* Size of heapmem's static heap; Contiki-NG builds heapmem.c with this file */
#define HEAPMEM_CONF_ARENA_SIZE 10240

/* PM2 keeps only 16 KB of RAM; PM1 keeps all 32 KB, so the network stack and exip fit */
#define LPM_CONF_MAX_PM 1

#endif /* PROJECT_CONF_H_ */
