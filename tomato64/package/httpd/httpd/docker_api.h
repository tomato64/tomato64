#ifndef __DOCKER_API_H__
#define __DOCKER_API_H__

extern void wi_docker_compose(char *url, int len, char *boundary);
extern void wo_docker(char *url);
extern void wo_docker_post(char *url);

#endif /* __DOCKER_API_H__ */
