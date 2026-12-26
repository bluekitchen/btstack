#ifndef BTSTACK_CONFIG_H
#define BTSTACK_CONFIG_H

#define HAVE_MALLOC
#define ENABLE_CLASSIC
#define ENABLE_BLE
#define HCI_ACL_PAYLOAD_SIZE 1024
#define HCI_INCOMING_PRE_BUFFER_SIZE 6

// Compatibility names expected by the legacy daemon's version event.
#define BTSTACK_MAJOR BTSTACK_VERSION_MAJOR
#define BTSTACK_MINOR BTSTACK_VERSION_MINOR

#endif
