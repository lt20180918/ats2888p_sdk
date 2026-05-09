#ifndef MSG_MANAGER_PRIVATE_H
#define MSG_MANAGER_PRIVATE_H

#include <msg_manager.h>

struct msg_listener
{
	sys_snode_t node;
	char * name;
	os_tid_t tid;
};

#define LISTENER_INFO(_node) CONTAINER_OF(_node, struct msg_listener, node)



#endif