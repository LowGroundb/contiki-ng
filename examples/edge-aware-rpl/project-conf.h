#ifndef PROJECT_CONF_H_
#define PROJECT_CONF_H_

#define LOG_CONF_LEVEL_RPL LOG_LEVEL_INFO

/* Enable Energest and Multi-Sink (2 concurrent DODAGs) */
#define ENERGEST_CONF_ON 1
#define RPL_CONF_MAX_DAG_PER_INSTANCE 2

/* Set to 0 for Baseline MRHOF, or 50/75/100 for Edge-Aware RPL */
#ifndef RPL_MRHOF_CONF_CPU_LOAD_WEIGHT
#define RPL_MRHOF_CONF_CPU_LOAD_WEIGHT 50
#endif

#endif /* PROJECT_CONF_H_ */
