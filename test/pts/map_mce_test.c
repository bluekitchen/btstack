/*
 * Copyright (C) 2014 BlueKitchen GmbH
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. Neither the name of the copyright holders nor the names of
 *    contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 * 4. Any redistribution, use, or modification is done solely for
 *    personal benefit and not for any commercial purpose or for
 *    monetary gain.
 *
 * THIS SOFTWARE IS PROVIDED BY BLUEKITCHEN GMBH AND CONTRIBUTORS
 * ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
 * FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL MATTHIAS
 * RINGWALD OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS
 * OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
 * AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF
 * THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 *
 * Please inquire about commercial licensing options at 
 * contact@bluekitchen-gmbh.com
 *
 */

#define BTSTACK_FILE__ "map_client_demo.c"

// *****************************************************************************
/* EXAMPLE_START(map_client_demo): Connect to MAP Messaging Server Equipment (MSE)
 *
 * @text Note: The Bluetooth address of the remote Phonbook server is hardcoded. 
 * Change it before running example, then use the UI to connect to it, to set and 
 * query contacts.
 */
// *****************************************************************************


#include "btstack_config.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "btstack_event.h"
#include "yxml.h"
#include "classic/goep_client.h"
#include "classic/goep_server.h"
#include "classic/map.h"
#include "classic/map_access_client.h"
#include "classic/map_notification_server.h"
#include "classic/map_util.h"
#include "classic/obex.h"
#include "classic/rfcomm.h"
#include "classic/sdp_server.h"

#ifdef HAVE_BTSTACK_STDIN
#include "btstack_stdin.h"
#include "btstack_debug.h"

#endif

#define MNS_SERVER_RFCOMM_CHANNEL_NR 1
#define MNS_SERVER_GOEP_PSM 0x1001

#ifdef ENABLE_PRINTF_TO_PKTLOG
#define MAP_PRINTF(format, ...)  do { printf(format, __VA_ARGS__); HCI_DUMP_LOG("PRT", HCI_DUMP_LOG_LEVEL_INFO,  format, ## __VA_ARGS__);} while (0)
#define btprintf MAP_PRINTF
#else
#define MAP_PRINTF printf
#define btprintf printf
#endif

#define NO_FOLDER_NAME ""

#ifndef BTSTACK_ARRAYSIZE
#define BTSTACK_ARRAYSIZE(x) (sizeof(x) / sizeof((x)[0]))
#endif

// local use only
#define NEXT_ARR_ENTRY(ptr, arr)        \
if (++ptr >= &arr[BTSTACK_ARRAYSIZE(arr)]) {    \
ptr = &arr[0];                      \
}

// forward declarations
static void hci_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);
static void map_notification_server_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);
static void map_access_client_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);

static void stdin_process(char c);

// map access clients
static map_access_client_t map_access_client_mas_0;
static map_access_client_t map_access_client_mas_1;
static map_application_parameters_t map_access_client_app_params;

#ifdef ENABLE_GOEP_L2CAP
// singleton instance
static uint8_t map_access_client_ertm_buffer_mas_0[4000];
static uint8_t map_access_client_ertm_buffer_mas_1[4000];
static l2cap_ertm_config_t map_access_client_ertm_config = {
        1,  // ertm mandatory
        2,  // max transmit, some tests require > 1
        2000,
        12000,
        512,    // l2cap ertm mtu
        4,
        4,
        1,      // 16-bit FCS
};
#endif

// msn client connection
static uint16_t mns_cid;

static bd_addr_t    remote_addr;
static const char * remote_addr_string = "001BDC0732EF";
// MBP2016/PTS: 001BDC08E25C

static const char* folders[] = { "telecom/msg/inbox", "telecom/msg/outbox", "telecom/msg/draft", "telecom/msg/delete", "telecom/msg","", NULL};
static const char * *folder_name = folders;
static map_message_handle_t message_handle = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
static map_message_handle_t message_handles[MAP_MESSAGE_TYPE_MAX] = { 0, };
static map_string_t handle_or_id_to_str_buffer;
static map_conversation_id_t conv_ids[MAP_MESSAGE_TYPE_MAX] = { 0, };
static map_conversation_id_t conv_id = { 0x00, };
static map_mse_time_t datetime;
static uint16_t max_list_count = 10;
static size_t step_number = 0;

static struct push_bmsg_s {
    const char* type;
    const char* bmsg;
} push_bmsgs[] = {
   {.type = "email",
   .bmsg =
"BEGIN:BMSG\r\n"
"VERSION:1.0\r\n"
"STATUS:UNREAD\r\n"
"TYPE:EMAIL\r\n"
"FOLDER:TELECOM/MSG/OUTBOX\r\n"
"BEGIN:VCARD\r\n"
"VERSION:2.1\r\n"
"N:IUT\r\n"
"EMAIL:member@iut.com\r\n"
"END:VCARD\r\n"
"BEGIN:BENV\r\n"
"BEGIN:VCARD\r\n"
"VERSION:2.1\r\n"
"N:PTS\r\n"
"EMAIL:Iut_emailaddress\r\n"
"END:VCARD\r\n"
"BEGIN:BENV\r\n"
"BEGIN:VCARD\r\n"
"VERSION:2.1\r\n"
"N:PTS1\r\n"
"EMAIL:PTS1@bluetooth.com\r\n"
"END:VCARD\r\n"
"BEGIN:BBODY\r\n"
"ENCODING:8BIT\r\n"
"LENGTH:4975\r\n"
"BEGIN:MSG\r\n"
"Date: Mon, 14 Mar 2014 09:09:09\r\n"
"Subject: PTS testing\r\n"
"From: PTS@bluetooth.com\r\n"
"To: IUT@bluetooth.com\r\n"
"\r\n"
"PTS EMAIL message \r\n"
"\r\n"
"\r\n"
"END:MSG\r\n"
"END:BBODY\r\n"
"END:BENV\r\n"
"END:BENV\r\n"
"END:BMSG\r\n" },
   {
.type = "IM",
.bmsg =
    "BEGIN:BMSG\r\n"
    "VERSION:1.1\r\n"
    "STATUS:UNREAD\r\n"
    "TYPE:IM\r\n"
    "FOLDER:TELECOM/MSG/INBOX\r\n"
    "EXTENDEDDATA:0:3;\r\n"
    "BEGIN:VCARD\r\n"
    "VERSION:2.1\r\n"
    "N:L;Marry\r\n"
    "X-BT-UCI:whateverapp:497654321@s.whateverapp.net\r\n"
    "END:VCARD\r\n"
    "BEGIN:BENV\r\n"
    "BEGIN:VCARD\r\n"
    "VERSION:2.1\r\n"
    "N:S.;Alois\r\n"
    "X-BT-UCI:whateverapp:4912345@s.whateverapp.net\r\n"
    "END:VCARD\r\n"
    "BEGIN:BBODY\r\n"
    "ENCODING:8BIT\r\n"
    "LENGTH:\r\n"
    "BEGIN:MSG\r\n"
    "Date: Fri, 1 Aug 2014 01:29:12 +01:00\r\n"
    "From: whateverapp:497654321@s.whateverapp.net\r\n"
    "To: whateverapp:4912345@s.whateverapp.net\r\n"
    "Content-Type: text/plain;\r\n"
    "\r\n"
    "Happy birthday\r\n"
    "END:MSG\r\n"
    "END:BBODY\r\n"
    "END:BENV\r\n"
    "END:BMSG\r\n"
},
{.type = "sms_cdma",
.bmsg =
"BEGIN:BMSG\r\n"
"VERSION:1.0\r\n"
"STATUS:UNREAD\r\n"
"TYPE:SMS_CDMA\r\n"
"FOLDER:TELECOM/MSG/INBOX\r\n"
"BEGIN:VCARD\r\n"
"VERSION:2.1\r\n"
"N:Joachim\r\n"
"TEL:00498912345678\r\n"
"END:VCARD\r\n"
"BEGIN:BENV\r\n"
"BEGIN:BBODY\r\n"
"ENCODING:G-7BIT\r\n"
"LENGTH:96\r\n"
"BEGIN:MSG\r\n"
"0191000E9100949821436587000011303231\r\n"
"12928211CC32FD34079DDF20737A8E4EBBCF21\r\n"
"END:MSG\r\n"
"END:BBODY\r\n"
"END:BENV\r\n"
"END:BMSG\r\n" },
{
.type = "email_attach",
.bmsg =
"BEGIN:BMSG\r\n"
"VERSION:1.0\r\n"
"STATUS:UNREAD\r\n"
"TYPE:EMAIL\r\n"
"FOLDER:TELECOM/MSG/OUTBOX\r\n"
"BEGIN:VCARD\r\n"
"VERSION:2.1\r\n"
"N:IUT\r\n"
"EMAIL:member@iut.com\r\n"
"END:VCARD\r\n"
"BEGIN:BENV\r\n"
"BEGIN:VCARD\r\n"
"VERSION:2.1\r\n"
"N:PTS\r\n"
"EMAIL:Iut_emailaddress\r\n"
"END:VCARD\r\n"
"BEGIN:BENV\r\n"
"BEGIN:VCARD\r\n"
"VERSION:2.1\r\n"
"N:PTS1\r\n"
"EMAIL:PTS1@bluetooth.com\r\n"
"END:VCARD\r\n"
"BEGIN:BBODY\r\n"
"ENCODING:8BIT\r\n"
"LENGTH:463\r\n"
"BEGIN:MSG\r\n"
"Date: Mon, 14 Mar 2014 09:09:09\r\n"
"Subject: PTS testing\r\n"
"From: PTS@bluetooth.com\r\n"
"To: IUT@bluetooth.com\r\n"
"MIME-Version: 1.0\r\n"
"Content-Type: multipart/mixed; boundary=\"boundary1\"\r\n"
"\r\n"
"--boundary1\r\n"
"Content-Type: text/plain; charset=\"UTF-8\"\r\n"
"\r\n"
"PTS EMAIL message\r\n"
"\r\n"
"--boundary1\r\n"
"Content-Type: text/plain; name=\"attachment.txt\"\r\n"
"Content-Disposition: attachment; filename=\"attachment.txt\"\r\n"
"Content-Transfer-Encoding: 7bit\r\n"
"\r\n"
"This is attachment\r\n"
"\r\n"
"--boundary1--\r\n"
"\r\n"
"END:MSG\r\n"
"END:BBODY\r\n"
"END:BENV\r\n"
"END:BENV\r\n"
"END:BMSG\r\n" },
};

static struct push_bmsg_s *push_bmsg = push_bmsgs;

static btstack_packet_callback_registration_t hci_event_callback_registration;

static uint16_t map_mas_0_cid;
static uint16_t map_mas_1_cid;
static uint8_t notification_filter = 0;
static bool srmp_flow_controll = false;

// MNS SDP Record
static uint8_t  map_message_notification_service_buffer[150];
const char * name = "MAP Service";

// UI
static uint8_t map_mas_instance_id = 0;
static uint16_t map_cid, auto_map_cid;
static enum {
    MCE_DEMO_IDLE,
    MCE_DEMO_NOTIFICATION_ENABLE,
    MCE_DEMO_NOTIFICATION_DISABLE,
} map_mce_state = MCE_DEMO_IDLE;

struct test_case_options {
    map_string_t folder_name;
    map_string_t name_header;
    map_conversation_id_t conv_id;
    uint16_t MaxListCount;
    uint16_t ListStartOffset;

    uint8_t SubjectLength;
    uint32_t ParameterMask;
    uint8_t FilterMessageType;

    map_mse_time_t FilterPeriodBegin;
    map_mse_time_t FilterPeriodEnd;

    uint8_t FilterReadStatus_unread;
    uint8_t FilterReadStatus_read;
    map_string_t FilterRecipient;

    map_string_t FilterOriginator;
    uint8_t FilterPriorityHigh;
    uint8_t FilterPriorityNonHigh;

    map_conversation_id_t ConversationID;
    map_string_t FilterMessageHandle;

    map_message_handle_t MapMessageHandle;
    uint8_t Attachment_OFF;
    uint8_t Attachment_ON;
    map_string_t Message_Handle;
    uint8_t ModifyText;
    uint8_t ModifyText_REPLACE;
    uint8_t ModifyText_PREPEND;
    uint8_t PresenceAvailability;
    uint8_t ChatState;
    map_mse_time_t LastActivity;
    map_mse_time_t FilterLastActivityBegin;
    map_mse_time_t FilterLastActivityEnd;
    uint8_t FilterReadStatus;
};

#if 0
static union mac_opts_u MMU_BV_04_steps[] =
{
    {.PushMessage = {.Message_Handle = (map_string_t*)"01234567", .ConversationID = (map_conversation_id_t*)"00112233445566"}},
};
#endif

typedef struct get_messages_listing_t {
    char* folder_name;
    map_conversation_id_t* conv_id;
    uint16_t* MaxListCount;
    uint16_t* ListStartOffset;

    uint8_t* SubjectLength;
    uint32_t* ParameterMask;
    uint8_t* FilterMessageType;

    map_mse_time_t* FilterPeriodBegin;
    map_mse_time_t* FilterPeriodEnd;

    uint8_t* FilterReadStatus;
    map_string_t* FilterRecipient;

    map_string_t* FilterOriginator;
    uint8_t* FilterPriority;

    map_conversation_id_t * ConversationID;
    map_string_t* FilterMessageHandle;
} get_messages_listing_t;

typedef struct push_message_s {
    map_string_t* name_header;
    uint8_t *Attachment;
    map_string_t * Message_Handle;
    map_conversation_id_t * ConversationID;
    uint8_t *ModifyText;
    uint16_t max_chunk_size;
} push_message_t;

typedef struct get_conversation_listing_s {
    map_conversation_id_t* ConversationID;
    uint16_t* MaxListCount;
    uint16_t* ListStartOffset;
    map_mse_time_t* FilterLastActivityBegin;
    map_mse_time_t* FilterLastActivityEnd;
    uint8_t* FilterReadStatus;
    map_string_t* FilterRecipient;
} get_conversation_listing_t;

typedef struct owner_status_s {
    map_message_handle_t* MapMessageHandle;
    map_conversation_id_t* ConversationID;
    uint8_t* PresenceAvailability;
    uint8_t* ChatState;
    map_mse_time_t* LastActivity;
} owner_status_t;

typedef struct message_status_s {
    map_app_param_sub_status_indicator_t *StatusIndicator;
    uint8_t *StatusValue;
    map_string_t* ExtendedData;
} message_status_t;

union mac_opts_u {
    get_messages_listing_t get_messages_listing;
    push_message_t push_message;
    get_conversation_listing_t get_conversation_listing;
    owner_status_t owner_status;
    message_status_t message_status;
};

/*
* PTC test case MAP/MCE/MFMH/BV/xx-C
*/
static struct test_case_options MFMH_BV_xx_options = {
    .Message_Handle = "12345678",
    .Attachment_OFF = MAP_APP_PARAM_SUB_ATTACHMENT_OFF,
    .Attachment_ON = MAP_APP_PARAM_SUB_ATTACHMENT_ON,
    .ModifyText_REPLACE = MAP_APP_PARAM_SUB_MODIFY_TEXT_REPLACE,
    .ModifyText_PREPEND = MAP_APP_PARAM_SUB_MODIFY_TEXT_PREPEND,
    .name_header = ""
};

static union mac_opts_u MFMH_BV_01_steps[] =
{
    {.push_message = {.Message_Handle = &MFMH_BV_xx_options.Message_Handle, .Attachment = &MFMH_BV_xx_options.Attachment_OFF , .ModifyText = &MFMH_BV_xx_options.ModifyText_REPLACE, .name_header = &MFMH_BV_xx_options.name_header}},
};


static union mac_opts_u MFMH_BV_02_steps[] =
{
    {.push_message = {.Message_Handle = &MFMH_BV_xx_options.Message_Handle, .Attachment = &MFMH_BV_xx_options.Attachment_ON , .ModifyText = &MFMH_BV_xx_options.ModifyText_REPLACE, .name_header = &MFMH_BV_xx_options.name_header}},
};

static union mac_opts_u MFMH_BV_03_steps[] =
{
    {.push_message = {.Message_Handle = &MFMH_BV_xx_options.Message_Handle, .Attachment = &MFMH_BV_xx_options.Attachment_OFF , .ModifyText = &MFMH_BV_xx_options.ModifyText_PREPEND, .name_header = &MFMH_BV_xx_options.name_header}},
};

static union mac_opts_u MFMH_BV_04_steps[] =
{
    {.push_message = {.Message_Handle = &MFMH_BV_xx_options.Message_Handle, .Attachment = &MFMH_BV_xx_options.Attachment_ON , .ModifyText = &MFMH_BV_xx_options.ModifyText_REPLACE, .name_header = &MFMH_BV_xx_options.name_header}},
};

static union mac_opts_u MFMH_BV_05_steps[] =
{
    {.push_message = {.Message_Handle = &MFMH_BV_xx_options.Message_Handle, .Attachment = &MFMH_BV_xx_options.Attachment_ON , .ModifyText = &MFMH_BV_xx_options.ModifyText_PREPEND, .name_header = &MFMH_BV_xx_options.name_header}},
};

enum status_indicator { readStatus = 0, deletedStatus = 1, setExtendedData = 2 };
enum status_value { no = 0, yes = 1 };

/*
* PTC test case MAP/MCE/MMB/BV-19-C has a long list of test steps with multiple settings
*/
static struct test_case_options MMB_BV_19_options = {
    .FilterMessageType = 0x1F,
    .FilterPeriodBegin = "20100101T000000",                       // set PTS IXIT "TSPX_filter_period_begin" to "20100101T000000"
    .FilterPeriodEnd = "20991231T125959",                       // set PTS IXIT "TSPX_filter_period_end" to "20991231T125959"
    .FilterReadStatus_read   = MAP_APP_PARAM_SUB_FILTER_READSTATUS_READ_ONLY,
    .FilterReadStatus_unread = MAP_APP_PARAM_SUB_FILTER_READSTATUS_UNREAD_ONLY,
    .FilterRecipient = "IUT",                                   // set PTS IXIT "TSPX_filter_recipient" to "IUT"
    .FilterOriginator = "PTS",                                   // set PTS IXIT "TSPX_filter_originator" to "PTS"
    .FilterPriorityHigh    = MAP_APP_PARAM_SUB_FILTER_PRIORITY_HIGH_PRIOS,
    .FilterPriorityNonHigh = MAP_APP_PARAM_SUB_FILTER_PRIORITY_NON_HIGH_PRIOS,
};

static union mac_opts_u MMB_BV_19_steps[] =
{
    {.get_messages_listing = {.FilterMessageType = &MMB_BV_19_options.FilterMessageType }},
    {.get_messages_listing = {.FilterPeriodBegin = &MMB_BV_19_options.FilterPeriodBegin }},
    {.get_messages_listing = {.FilterPeriodEnd   = &MMB_BV_19_options.FilterPeriodEnd   }},
    {.get_messages_listing = {.FilterPeriodBegin = &MMB_BV_19_options.FilterPeriodBegin, .FilterPeriodEnd = &MMB_BV_19_options.FilterPeriodEnd }},
    {.get_messages_listing = {.FilterReadStatus  = &MMB_BV_19_options.FilterReadStatus_read }},
    {.get_messages_listing = {.FilterReadStatus  = &MMB_BV_19_options.FilterReadStatus_unread }},
    {.get_messages_listing = {.FilterRecipient   = &MMB_BV_19_options.FilterRecipient }},
    {.get_messages_listing = {.FilterOriginator  = &MMB_BV_19_options.FilterOriginator }},
    {.get_messages_listing = {.FilterPriority    = &MMB_BV_19_options.FilterPriorityHigh }},
    {.get_messages_listing = {.FilterPriority    = &MMB_BV_19_options.FilterPriorityNonHigh }},
};

/*
* PTC test case MAP/MCE/MMB/BV-27-C requires individual settings
*/
static struct test_case_options MMB_BV_27_options = {
    .ConversationID = "3909231965",
};

static union mac_opts_u MMB_BV_27_steps[] =
{
    {.get_messages_listing = {.ConversationID = &MMB_BV_27_options.ConversationID }},
};

/*
* PTC test case MAP/MCE/MMB/BV-28-C requires individual settings
*/
static struct test_case_options MMB_BV_28_options = {
    .MaxListCount = 0,
};

static union mac_opts_u MMB_BV_28_steps[] =
{
    {.get_messages_listing = {.MaxListCount = &MMB_BV_28_options.MaxListCount }},
};

/*
* PTC test case MAP/MCE/MMB/BV-29-C requires individual settings
*/
static struct test_case_options MMB_BV_29_options = {
    .MaxListCount = 0,
};

static union mac_opts_u MMB_BV_29_steps[] =
{
    {.get_conversation_listing = {.MaxListCount = &MMB_BV_29_options.MaxListCount }},
};

/*
* PTC test case MAP/MCE/MMB/BV-30-C requires individual settings
*/
static struct test_case_options MMB_BV_30_options = {
    .FilterLastActivityBegin = "20100101T000000", // needs to fit exactly PTS IXIT TSPX_filter_last_activity_begin
    .FilterLastActivityEnd   = "20111231T125959", // needs to fit exactly PTS IXIT TSPX_filter_last_activity_end
};

static union mac_opts_u MMB_BV_30_steps[] =
{
    {.get_conversation_listing = {.FilterLastActivityBegin = &MMB_BV_30_options.FilterLastActivityBegin,  .FilterLastActivityEnd = &MMB_BV_30_options.FilterLastActivityEnd}},
};

/*
* PTC test case MAP/MCE/MMB/BV-31-C requires individual settings
*/
static struct test_case_options MMB_BV_31_options = {
    .FilterReadStatus = MAP_APP_PARAM_SUB_FILTER_READSTATUS_UNREAD_ONLY,
};

static union mac_opts_u MMB_BV_31_steps[] =
{
    {.get_conversation_listing = {.FilterReadStatus = &MMB_BV_31_options.FilterReadStatus }},
};

/*
* PTC test case MAP/MCE/MMB/BV-32-C requires individual settings
*/
static struct test_case_options MMB_BV_32_options = {
    .FilterRecipient = "IUT",
};

static union mac_opts_u MMB_BV_32_steps[] =
{
    {.get_conversation_listing = {.FilterRecipient = &MMB_BV_32_options.FilterRecipient }},
};

static union mac_opts_u MMB_BV_33_steps[] =
{
    //{.GetMessagesListing = {.FilterMessageHandle = (map_string_t*)"\x12\x12\x12\x12\x12\x12\x12\x12\x12\x12\x12\x12\x12\x12\x12\x12"}},//&MMB_BV_32_options.FilterMessageHandle}},//&handle_or_id_to_str_buffer }},
    //{.GetMessagesListing = {.FilterMessageHandle = &handle_or_id_to_str_buffer }},
    {.get_messages_listing = {.FilterMessageHandle = &handle_or_id_to_str_buffer }},
    {.get_messages_listing = {.FilterMessageHandle = (map_string_t*)"\x12\x12\x12\x12"}},
    {.get_messages_listing = {.FilterMessageHandle = (map_string_t*)"\x12\x12\x12\x12\x12\x12\x12\x12\x12\x12\x12\x12\x12\x12\x12\x12"}},
};

static struct test_case_options OwnerStatus = {
    .MapMessageHandle = "\x12\x12\x12\x12",
    .PresenceAvailability = 0x12,
    .ChatState = 0x34,
    .FilterLastActivityBegin = "20140612T105430+0100"
};

static union mac_opts_u ownerstatus[] =
{
    {.owner_status = {.PresenceAvailability = &OwnerStatus.PresenceAvailability, .ChatState = &OwnerStatus.ChatState, .MapMessageHandle = &OwnerStatus.MapMessageHandle }},
};

 static struct test_case_s {
    int nr;
    const char *descr;
    const char *keysequ;
    union mac_opts_u *steps;
    size_t cnt;
    const char *info;
 } test_cases[] = {       
#define STEPS(steps_array) .steps = (void*)steps_array, . cnt = BTSTACK_ARRAYSIZE(steps_array)
    {.nr = 1, .descr = "MAP/MCE/SGSIT/SERR/BV-02-I" , .keysequ = "a"},
    {.nr = 2, .descr = "MAP/MCE/SGSIT/ATTR/BV-08-I" , .keysequ = "a"},
    {.nr = 3, .descr = "MAP/MCE/SGSIT/ATTR/BV-09-I" , .keysequ = "a"},
    {.nr = 4, .descr = "MAP/MCE/SGSIT/ATTR/BV-10-I" , .keysequ = "a"},
    {.nr = 5, .descr = "MAP/MCE/SGSIT/ATTR/BV-11-I" , .keysequ = "a"},
    {.nr = 6, .descr = "MAP/MCE/SGSIT/ATTR/BV-12-I" , .keysequ = "a"},
    {.nr = 7, .descr = "MAP/MCE/SGSIT/OFFS/BV-02-I" , .keysequ = "a"},
    {.nr = 8, .descr = "MAP/MCE/CGSIT/SFC/BV-01-I"  , .keysequ = "a"},
    {.nr = 9, .descr = "MAP/MCE/MSM-BV-01-I"        , .keysequ = "a"},
    {.nr = 10, .descr = "MAP/MCE/MSM-BV-02-I"       , .keysequ = "an"},
    {.nr = 11, .descr = "MAP/MCE/MSM-BV-03-I"       , .keysequ = "anNA"},
    {.nr = 12, .descr = "MAP/MCE/MSM-BV-04-I"       , .keysequ = "aA"},
    {.nr = 13, .descr = "MAP/MCE/MSM-BV-13-I"       , .keysequ = "abn"},
    {.nr = 14, .descr = "MAP/MCE/MSM-BV-14-I"       , .keysequ = "abnNAB"},
    {.nr = 15, .descr = "MAP/MCE/MNR-BV-01-I"       , .keysequ = "anN"},
    {.nr = 16, .descr = "MAP/MCE/MNR-BV-02-I"       , .keysequ = "an"},
    {.nr = 17, .descr = "MAP/MCE/MMB/BV-01-C"       , .keysequ = "af"},
    {.nr = 18, .descr = "MAP/MCE/MMB/BV-02-C"       , .keysequ = "ap"},
    {.nr = 19, .descr = "MAP/MCE/MMB/BV-03-C"       , .keysequ = "aF"},
    {.nr = 20, .descr = "MAP/MCE/MMB/BV-19-C"       , .keysequ = "apMsMsMsMsMsMsMsMsMsMs",      STEPS(MMB_BV_19_steps)},
    {.nr = 21, .descr = "MAP/MCE/MMB/BV-04-C"       , .keysequ = "apF1g"},
    {.nr = 22, .descr = "MAP/MCE/MMB/BV-17-C"       , .keysequ = "apF4g"},
    {.nr = 23, .descr = "MAP/MCE/MMB/BV-06-C"       , .keysequ = "apF2g"},
    {.nr = 24, .descr = "MAP/MCE/MMB/BV-07-C"       , .keysequ = "apF1r2r4r5rAb3rB"},
    {.nr = 25, .descr = "MAP/MCE/MMB/BV-08-C"       , .keysequ = "aPIFA"},
    {.nr = 26, .descr = "MAP/MCE/MMB/BV-21-C"       , .keysequ = "apF5g"},
    {.nr = 27, .descr = "MAP/MCE/MMB/BV-26-C"       , .keysequ = "aC"},
    {.nr = 28, .descr = "MAP/MCE/MMB/BV-27-C"       , .keysequ = "aM",                         STEPS(MMB_BV_27_steps)},
    {.nr = 29, .descr = "MAP/MCE/MMB/BV-28-C"       , .keysequ = "aM",                         STEPS(MMB_BV_28_steps)},
    {.nr = 30, .descr = "MAP/MCE/MMB/BV-29-C"       , .keysequ = "aC",                         STEPS(MMB_BV_29_steps)},
    {.nr = 31, .descr = "MAP/MCE/MMB/BV-30-C"       , .keysequ = "aC",                         STEPS(MMB_BV_30_steps)},
    {.nr = 32, .descr = "MAP/MCE/MMB/BV-31-C"       , .keysequ = "aC",                         STEPS(MMB_BV_31_steps) },
    {.nr = 33, .descr = "MAP/MCE/MMB/BV-32-C"       , .keysequ = "aC",                         STEPS(MMB_BV_32_steps)},
    {.nr = 34, .descr = "MAP/MCE/MMB/BV-33-C"       , .keysequ = "apM1M",                      STEPS(MMB_BV_33_steps), .info = "PASS at MR, FAIL at MW"},
    {.nr = 35, .descr = "MAP/MCE/MMB/BV-48-C"       , .keysequ = "apM1e"},
    {.nr = 36, .descr = "MAP/MCE/MMD/BV-01-C"       , .keysequ = "apF1d2d4d5dAb3dB"},
    {.nr = 37, .descr = "MAP/MCE/MMD/BV-03-C"       , .keysequ = "anpF5d"},
    {.nr = 38, .descr = "MAP/MCE/MMU/BV-01-C"       , .keysequ = "apuuuuAbpUUuB"},
    {.nr = 39, .descr = "MAP/MCE/MMU/BV-04-C"       , .keysequ = "apUu"},
    {.nr = 40, .descr = "MAP/MCE/MMU/BV-05-C"       , .keysequ = "apF5c"},
    {.nr = 41, .descr = "MAP/MCE/MMU/BV-06-C"       , .keysequ = "apF5c"},
    {.nr = 42, .descr = "MAP/MCE/MMN/BV-01-C"       , .keysequ = "an"},
    {.nr = 43, .descr = "MAP/MCE/MMN/BV-03-C"       , .keysequ = "an",                                                 .info = "FAIL - we dont answer the second PUT-continue of PTS' map-event-report"},
    {.nr = 44, .descr = "MAP/MCE/MMN/BV-05-C"       , .keysequ = "anm"},
    {.nr = 45, .descr = "MAP/MCE/MMI/BV-01-C"       , .keysequ = "ai"},
    {.nr = 46, .descr = "MAP/MCE/MFB/BV-01"         , .keysequ = "",                                                   .info = "no need to run any command, PTS just requests our SDP record and passes"},
    {.nr = 47, .descr = "MAP/MCE/MFB/BV-03"         , .keysequ = "a"},
    {.nr = 48, .descr = "MAP/MCE/MFB/BV-04"         , .keysequ = "an"},
    {.nr = 49, .descr = "MAP/MCE/MFB/BV-06"         , .keysequ = "a"},
    {.nr = 50, .descr = "MAP/MCE/MFMH/BV-01-C"      , .keysequ = "aPpu",                     STEPS(MFMH_BV_01_steps)},
    {.nr = 51, .descr = "MAP/MCE/MFMH/BV-02-C"      , .keysequ = "aPpu",                     STEPS(MFMH_BV_02_steps)},
    {.nr = 52, .descr = "MAP/MCE/MFMH/BV-03-C"      , .keysequ = "aPpu",                     STEPS(MFMH_BV_03_steps)},
    {.nr = 53, .descr = "MAP/MCE/MFMH/BV-04-C"      , .keysequ = "aPpu",                     STEPS(MFMH_BV_04_steps)},
    {.nr = 54, .descr = "MAP/MCE/MFMH/BV-05-C"      , .keysequ = "aPpu",                     STEPS(MFMH_BV_05_steps)},
    {.nr = 55, .descr = "MAP/MCE/GOEP/BC/BV-02-C"   , .keysequ = "apPu"},
    {.nr = 56, .descr = "MAP/MCE/GOEP/BC/BV-04-C"   , .keysequ = "aM"},
    {.nr = 57, .descr = "MAP/MCE/GOEP/ROB/BV-01-C"  , .keysequ = "an"},
    {.nr = 58, .descr = "MAP/MCE/GOEP/ROB/BV-02-C"  , .keysequ = "an"},
    {.nr = 59, .descr = "MAP/MCE/GOEP/BC/BV-01-C"   , .keysequ = "a"},
    {.nr = 60, .descr = "MAP/MCE/GOEP/SRM/BV-03-C"  , .keysequ = "au"},
    {.nr = 61, .descr = "MAP/MCE/GOEP/SRM/BV-07-C"  , .keysequ = "aM"},
    {.nr = 62, .descr = "MAP/MCE/GOEP/SRMP/BV-01-C" , .keysequ = "au"},
    {.nr = 63, .descr = "MAP/MCE/GOEP/SRMP/BV-04-C" , .keysequ = "aSM"},
    {.nr = 64, .descr = "MAP/MCE/GOEP/SRMP/BV-05-C" , .keysequ = "aSM"},
    {.nr = 65, .descr = "MAP/MCE/GOEP/SRMP/BV-06-C" , .keysequ = "aM"},
    {.nr = 66, .descr = "MAP/MCE/GOEP/SRMP/BI-01-C" , .keysequ = "aM"},
 };
static struct test_case_s *ptc = test_cases;
int keysequ_idx = 0;

static btstack_timer_source_t keypress_timer;
static void keypress_timer_cb(btstack_timer_source_t* ts) {
    char key = ptc->keysequ[keysequ_idx];
    // we wait 1s after each keypress. 3s for a connect attempts
    uint32_t timeout_ms = (key == 'a' || key == 'b' || key == 'n' || key == 'F' || key == 'M') ? 3000 : 1000;

    log_debug("Timer keypress <%c> %u ms", key, timeout_ms);
    stdin_process(key);
    
    // last key in sequence?
    if (ptc->keysequ[++keysequ_idx] == '\0') {
        keysequ_idx = 0;
        btstack_run_loop_remove_timer(ts);
        log_debug("Timer removed");
    // progress with next key in sequence
    } else {
        // Re-Arm Timer
        log_debug("Timer re-armed");
        btstack_run_loop_set_timer(ts, timeout_ms);
        btstack_run_loop_add_timer(ts);
    }
}
static void init_keypress_timer(void) {
    btstack_run_loop_set_timer_handler(&keypress_timer, keypress_timer_cb);
    btstack_run_loop_set_timer(&keypress_timer, 10);
    btstack_run_loop_add_timer(&keypress_timer);
    log_debug("Timer set");
}

static void next_push_bmsg(void) {
    // cycle throug all push bmsgs
    NEXT_ARR_ENTRY(push_bmsg, push_bmsgs);
}

static void next_test_case(void) {
    // cycle throug all test cases
    NEXT_ARR_ENTRY(ptc, test_cases);
    // init test cases
    keysequ_idx = 0;
    // init optional test steps
    step_number = 0;
}

void client_connect(int mas_id)
{
    uint16_t* pmap_mas_x_cid = mas_id == 0 ? &map_mas_0_cid : &map_mas_1_cid;
    map_access_client_t* pmap_access_client_mas_x = mas_id == 0 ? &map_access_client_mas_0 : &map_access_client_mas_1;
#ifdef ENABLE_GOEP_L2CAP
    uint8_t* pmap_access_client_ertm_buffer_mas_x = mas_id == 0 ? map_access_client_ertm_buffer_mas_0 : map_access_client_ertm_buffer_mas_1;
#endif
    if (*pmap_mas_x_cid == 0) {
        btprintf("[+] Connecting to MAS ID #%u of %s...\n", mas_id, bd_addr_to_str(remote_addr));
#ifdef ENABLE_GOEP_L2CAP
        map_access_client_connect(pmap_access_client_mas_x, &map_access_client_ertm_config,
            sizeof(map_access_client_ertm_buffer_mas_0),
            pmap_access_client_ertm_buffer_mas_x, &map_access_client_packet_handler, remote_addr, mas_id, pmap_mas_x_cid);
#else
        map_access_client_connect(pmap_access_client_mas_x, NULL, 0, NULL, &map_access_client_packet_handler, remote_addr, mas_id, pmap_mas_x_cid);
#endif
    }
    else {
        btprintf("[+] Switching to MAP ID #0, map_cid %u\n", *pmap_mas_x_cid);
    }
    map_mas_instance_id = mas_id;
    map_cid = *pmap_mas_x_cid;
}

#ifdef HAVE_BTSTACK_STDIN
// Testing User Interface
static void show_usage(void){
    bd_addr_t iut_address;
    gap_local_bd_addr(iut_address);

    btprintf("\n--- Bluetooth MAP Client Test Console %s ---\n", bd_addr_to_str(iut_address));
    if (map_cid != 0){
        btprintf("MAP instance ID #%u, map cid %u\n", map_mas_instance_id, map_cid);
    }
    btprintf("Selected Path: '%s'\n", *folder_name);
    btprintf("\n");
    if (map_mas_0_cid == 0){
        btprintf("a - establish connection to MAS ID #0 - %s\n", bd_addr_to_str(remote_addr));
    } else {
        btprintf("a - select MAS ID #0 - %s\n", bd_addr_to_str(remote_addr));
        btprintf("A - disconnect from MAS ID 0 - %s\n", bd_addr_to_str(remote_addr));
    }
    if (map_mas_1_cid == 0){
        btprintf("b - establish connection to MAS ID #1 - %s\n", bd_addr_to_str(remote_addr));
    } else {
        btprintf("b - select MAS ID #1 - %s\n", bd_addr_to_str(remote_addr));
        btprintf("B - disconnect from MAS ID 1 - %s\n", bd_addr_to_str(remote_addr));
    }
    btprintf("X   - eXecute current test case key sequence (%d:%s %s)\n", ptc->nr, ptc->descr, ptc->keysequ);
    btprintf("x   - cycle through test cases\n");
    btprintf("s   - cycle through test steps\n");
    btprintf("I   - request an update on the Inbox\n");
    btprintf("p   - set path '%s'\n", *folder_name);
    btprintf("P   - select next path '%s'\n", *folder_name);
    btprintf("f   - get folder listing\n");
    btprintf("M   - get message listing for current folder max_list_count:%u, conv_id: %02x %02x %02x %02x %02x %02x %02x %02x...\n", max_list_count,
        conv_id[0], conv_id[1], conv_id[2], conv_id[3], conv_id[4], conv_id[5], conv_id[6], conv_id[7]);
    btprintf("C   - get conversation listing\n");
    btprintf("1-6 - Select message (1:email 2:sms_gsm 3:sms_cdma 4:mms 5:im 6:unknown)\n");
    btprintf("g   - Get selected message "); printf_hexdump(message_handle, sizeof(message_handle));
    btprintf("u   - Upload (Push) message <%.20s>\n", push_bmsg->type);
    btprintf("U   - cycle through Push message types <%.20s>\n", push_bmsg->type);
    btprintf("r   - Mark selected messages as read\n");
    btprintf("R   - Mark selected messages as unread\n");
    btprintf("d   - Mark selected messages as deleted\n");
    btprintf("e   - Set extended data of selected message to '+1'\n");
    btprintf("n   - enable notifications for all MAS\n");
    btprintf("N   - disable notifications for all MAS\n");
    btprintf("m   - toggle notification filter for new messages\n");
    btprintf("S   - toggle SRMP flow controll (%s)\n", srmp_flow_controll ? "on" : "off");
    btprintf("i   - get MAS Instance Information\n");
    btprintf("t   - disconnect MNS Client\n");
    btprintf("\n");
}

static void mce_demo_select_mas_instance(uint8_t instance){
    switch (instance){
        case 0:
            map_mas_instance_id = 0;
            auto_map_cid = map_mas_0_cid;
            break;
        case 1:
            map_mas_instance_id = 1;
            auto_map_cid = map_mas_1_cid;
            break;
        default:
            btstack_unreachable();
            break;
    }
}

static void stdin_process(char c){
    uint8_t status = ERROR_CODE_SUCCESS;
    map_app_param_sub_status_indicator_t StatusIndicator = MAP_APP_PARAM_SUB_STATUS_INDICATOR_READ_STATUS;
    uint8_t StatusValue = yes;

    switch (c){
    case 'x':
        next_test_case();
        btprintf("[+] selected key sequence %d:%s %s\n", ptc->nr, ptc->descr, ptc->keysequ);
        break;
    case 'X':
        init_keypress_timer();
        btprintf("[+] eXecute keypress sequence <%s>\n", ptc->keysequ);
        break;
    case 's':
        btprintf("[+] selected next test step\n");
        /* iterate through test steps */
        if (ptc->steps && ++step_number >= ptc->cnt) {
            step_number = 0;
        }
        break;
    case 'a':            
        client_connect(0);
        mce_demo_select_mas_instance(0);
        break;
    case 'A':
        btprintf("[+] Disconnect MAP ID #0 from %s...\n", bd_addr_to_str(remote_addr));
        map_access_client_disconnect(map_mas_0_cid);
        map_mas_0_cid = 0;
        break;
    case 'b':
        client_connect(1);
        mce_demo_select_mas_instance(1);
        break;
    case 'B':
        btprintf("[+] Disconnect MAP ID #1 from %s...\n", bd_addr_to_str(remote_addr));
        map_access_client_disconnect(map_mas_1_cid);
        map_mas_1_cid = 0;
        break;
    case 'I':
        btprintf("[+] Requesting Inbox update\n");
        map_access_client_update_inbox(map_cid);
        break;
    case 'p':
        btprintf("[+] Set *folder_name \'%s\'\n", *folder_name);
        map_access_client_set_path(map_cid, *folder_name);
        break;
    case 'P':
        if (*(++folder_name) == NULL)
            folder_name = folders;
        btprintf("[+] Set folder_name to \'%s\'\n", *folder_name);
        break;
    case 'f':
        btprintf("[+] Get folder listing\n");
        map_access_client_get_folder_listing(map_cid, NULL);
        break;
    case 'F':
        btprintf("[+] Get message listing for folder \'%s\'\n", "");
        map_access_client_get_message_listing(map_cid, NO_FOLDER_NAME, NULL);
        break;
    case 'M':{
        char * folder_name = ptc->steps == NULL ? NO_FOLDER_NAME : ptc->steps[step_number].get_messages_listing.folder_name;
        btprintf("[+] Get message listing for folder \'%s\'\n", folder_name);
        map_access_client_get_message_listing(map_cid, folder_name, NULL);
        break;
    }
    case 'C':
        btprintf("[+] Get conversation listing\n");
        if (ptc->steps == NULL){
            map_access_client_get_conversation_listing(map_cid, NULL);
        } else {
            get_conversation_listing_t get_conversation_listing = (get_conversation_listing_t)ptc->steps[step_number].get_conversation_listing;
            uint16_t MaxListCount = *get_conversation_listing.MaxListCount;
            uint16_t ListStartOffset = *get_conversation_listing.ListStartOffset;

            map_util_app_param_init_header(&map_access_client_app_params);
            map_util_app_param_set_max_list_count(&map_access_client_app_params, MaxListCount);
            map_util_app_param_set_list_start_offset(&map_access_client_app_params, ListStartOffset);
            map_access_client_get_conversation_listing(map_cid, &map_access_client_app_params);
        }
        break;
    case 'i':
        btprintf("[+] Get MAS instance info for default instance\n");
        map_access_client_get_mas_instance_info(map_cid, 0);
        break;
    case '0':
        btprintf("[+] Select last listed \"unknown\" message\n");
        memcpy((uint8_t *) message_handle, message_handles[MAP_MESSAGE_TYPE_UNKNOWN], MAP_MESSAGE_HANDLE_SIZE);
        break;
    case '1':
        btprintf("[+] Select last listed \"email\" message\n");
        memcpy((uint8_t *) message_handle, message_handles[MAP_MESSAGE_TYPE_EMAIL], MAP_MESSAGE_HANDLE_SIZE);
        memcpy((uint8_t*)conv_id, conv_ids[MAP_MESSAGE_TYPE_EMAIL], MAP_CONVERSATION_ID_SIZE);
        btstack_bytes_to_hex((char*)handle_or_id_to_str_buffer, (const uint8_t *) message_handle, MAP_MESSAGE_HANDLE_SIZE);
        break;
    case '2':
        btprintf("[+] Select last listed \"sms_gsm\" message\n");
        memcpy((uint8_t *) message_handle, message_handles[MAP_MESSAGE_TYPE_SMS_GSM], MAP_MESSAGE_HANDLE_SIZE);
        break;
    case '3':
        btprintf("[+] Select last listed \"sms_cmda\" message\n");
        memcpy((uint8_t *) message_handle, message_handles[MAP_MESSAGE_TYPE_SMS_CDMA], MAP_MESSAGE_HANDLE_SIZE);
        break;
    case '4':
        btprintf("[+] Select last listed \"mms\" message\n");
        memcpy((uint8_t *) message_handle, message_handles[MAP_MESSAGE_TYPE_MMS], MAP_MESSAGE_HANDLE_SIZE);
        break;
    case '5':
        btprintf("[+] Select last listed \"im\" message\n");
        memcpy((uint8_t *) message_handle, message_handles[MAP_MESSAGE_TYPE_IM], MAP_MESSAGE_HANDLE_SIZE);
        break;
    case 'g':
        btprintf("[+] Get selected message\n");
        map_util_app_param_init_header(&map_access_client_app_params);
        map_util_app_param_set_attachment(&map_access_client_app_params, MAP_APP_PARAM_SUB_ATTACHMENT_ON);
        map_access_client_get_message_with_handle(map_cid, message_handle, &map_access_client_app_params);
        break;
    case 'u':{
        btprintf("[+] Upload (PUT/PUSH) bmsg (%s)\n", push_bmsg->type);
        push_message_t * push_message = (push_message_t*)&ptc->steps[step_number];
        const char * folder_name = (const char *) push_message->name_header;
        map_message_handle_t message_handle;
        btstack_hex_to_bytes((uint8_t *) message_handle, MAP_MESSAGE_HANDLE_SIZE, (const char *) push_message->Message_Handle);

        const map_app_param_sub_attachment_t attachment   = *push_message->Attachment == MFMH_BV_xx_options.Attachment_OFF ? MAP_APP_PARAM_SUB_ATTACHMENT_OFF : MAP_APP_PARAM_SUB_ATTACHMENT_ON;
        const map_app_param_sub_modify_text_t modify_text = *push_message->ModifyText == MFMH_BV_xx_options.ModifyText_REPLACE ? MAP_APP_PARAM_SUB_MODIFY_TEXT_REPLACE : MAP_APP_PARAM_SUB_MODIFY_TEXT_PREPEND;

        map_util_app_param_init_header(&map_access_client_app_params);


        map_util_app_param_set_message_handle(&map_access_client_app_params, message_handle);
        map_util_app_param_set_attachment(&map_access_client_app_params, attachment);
        map_util_app_param_set_modify_text(&map_access_client_app_params, modify_text);

        map_access_client_push_message(map_cid, folder_name, (const uint8_t*) push_bmsg->bmsg, (uint16_t)strlen(push_bmsg->bmsg), &map_access_client_app_params);
        break;
    }
    case 'U':
        next_push_bmsg();
        btprintf("[+] Switched to next push bmsg (%s)\n", push_bmsg->type);
        break;
    case 'r': {
        btprintf("[+] Mark selected messages as read\n");
        static map_app_param_sub_status_indicator_t StatusIndicator = MAP_APP_PARAM_SUB_STATUS_INDICATOR_READ_STATUS;
        static map_app_param_sub_status_value_t StatusValue = MAP_APP_PARAM_SUB_STATUS_VALUE_YES;

        map_util_app_param_init_header(&map_access_client_app_params);
        map_util_app_param_set_status_indicator(&map_access_client_app_params, StatusIndicator);
        map_util_app_param_set_status_value(&map_access_client_app_params, StatusValue);

        map_access_client_set_message_status(map_cid, message_handle, &map_access_client_app_params);
        break;
    }
    case 'R': {
        printf("[+] Mark selected message as unread\n");
        static map_app_param_sub_status_indicator_t StatusIndicator = MAP_APP_PARAM_SUB_STATUS_INDICATOR_READ_STATUS;
        static map_app_param_sub_status_value_t StatusValue = MAP_APP_PARAM_SUB_STATUS_VALUE_NO;

        map_util_app_param_init_header(&map_access_client_app_params);
        map_util_app_param_set_status_indicator(&map_access_client_app_params, StatusIndicator);
        map_util_app_param_set_status_value(&map_access_client_app_params, StatusValue);

        map_access_client_set_message_status(map_cid, message_handle, &map_access_client_app_params);
        break;
    }
    case 'd':{
        printf("[+] Mark selected message as deleted\n");
        static map_app_param_sub_status_indicator_t StatusIndicator = MAP_APP_PARAM_SUB_STATUS_INDICATOR_DELETED_STATUS;
        static map_app_param_sub_status_value_t StatusValue = MAP_APP_PARAM_SUB_STATUS_VALUE_YES;

        map_util_app_param_init_header(&map_access_client_app_params);
        map_util_app_param_set_status_indicator(&map_access_client_app_params, StatusIndicator);
        map_util_app_param_set_status_value(&map_access_client_app_params, StatusValue);

        map_access_client_set_message_status(map_cid, message_handle, &map_access_client_app_params);
        break;
    }
    case 'e':{
        btprintf("[+] Set extended data of selected message to '+1'\n");
        static map_app_param_sub_status_indicator_t StatusIndicator = MAP_APP_PARAM_SUB_STATUS_INDICATOR_SET_EXTENDED_DATA;
        static char * ExtendedData = "+1";

        map_util_app_param_init_header(&map_access_client_app_params);
        map_util_app_param_set_status_indicator(&map_access_client_app_params, StatusIndicator);
        map_util_app_param_set_extended_data(&map_access_client_app_params, ExtendedData);

        map_access_client_set_message_status(map_cid, message_handle, &map_access_client_app_params);
        break;
    }
    case 'c':{
        btprintf("[+] Change owner status of selected message\n");
        owner_status_t * owner_status = (owner_status_t*)&ownerstatus[0];

        map_util_app_param_init_header(&map_access_client_app_params);
        map_util_app_param_set_presence_availability(&map_access_client_app_params, *owner_status->PresenceAvailability);
        map_util_app_param_set_chat_state(&map_access_client_app_params, *owner_status->ChatState);
        map_access_client_set_owner_status(map_cid, &map_access_client_app_params);
        break;
    }
    case 'o':
        btprintf("[+] Get owner status of selected message\n");
        const map_conversation_id_t conversation_id = {0}; // PTS 8.7.0 doesnt check the contents so its random

        map_util_app_param_init_header(&map_access_client_app_params);
        map_util_app_param_set_conversation_id(&map_access_client_app_params, conversation_id);
        map_access_client_get_owner_status(map_cid, &map_access_client_app_params);
        break;

    case 'n':
        // enable notifications for all/both mas instances
        mce_demo_select_mas_instance(0);
        map_mce_state = MCE_DEMO_NOTIFICATION_ENABLE;
        btprintf("[+] Enable notifications auto_map_cid %u\n", auto_map_cid);
        status = map_access_client_set_notifications(auto_map_cid, true);
        break;
    case 'N':
        // disable notifications for all/both mas instances
        mce_demo_select_mas_instance(0);
        map_mce_state = MCE_DEMO_NOTIFICATION_DISABLE;
        btprintf("[+] Disable notifications auto_map_cid %u\n", auto_map_cid);
        map_access_client_set_notifications(auto_map_cid, false);
        break;
    case 'm':
        notification_filter = !notification_filter;
        btprintf("[+] Notification filter for new messages %s\n", notification_filter ? "enabled" : "disabled");
        map_access_client_set_notification_filter(map_cid, notification_filter ? 0x01 : 0xffffffff);
        break;
    case 'S':
        srmp_flow_controll = !srmp_flow_controll;
        btprintf("[+] Set SRMP flow control %s)\n", srmp_flow_controll ? "on":"off");
        map_access_client_set_flow_control_mode(map_cid, srmp_flow_controll);
        break;
    case 't':
        btprintf("[+] Disconnect MNS Client\n");
        map_notification_server_disconnect(mns_cid);
        break;
    default:
        show_usage();
        break;
    }
    if (status != ERROR_CODE_SUCCESS){
        btprintf("ERROR CODE 0x%02x!\n", status);
    }
}

// packet handler for interactive console
static void hci_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);
    uint8_t status;
    map_message_type_t msg_type;
    map_message_status_t msg_status;
    uint16_t cid;

    int value_len;
    char value[MAP_MAX_VALUE_LEN];
    memset(value, 0, MAP_MAX_VALUE_LEN);
    bd_addr_t event_addr;

    switch (packet_type){
        case HCI_EVENT_PACKET:
            switch (hci_event_packet_get_type(packet)) {
                case BTSTACK_EVENT_STATE:
                    // BTstack activated, get started 
                    if (btstack_event_state_get_state(packet) == HCI_STATE_WORKING){
                        show_usage();
                    }
                    break;

                case HCI_EVENT_PIN_CODE_REQUEST:
                    // inform about pin code request
                    btprintf("Pin code request - using '0000'\n");
                    hci_event_pin_code_request_get_bd_addr(packet, event_addr);
                    gap_pin_code_response(event_addr, "0000");
                    break;

                case HCI_EVENT_USER_CONFIRMATION_REQUEST:
                    btprintf("SSP User Confirmation Request with numeric value '%06u'\n",
                             (unsigned int) hci_event_user_confirmation_request_get_numeric_value(packet));
                    btprintf("SSP User Confirmation Auto accept\n");
                    hci_event_user_confirmation_request_get_bd_addr(packet, event_addr);
                    gap_ssp_confirmation_response(event_addr);
                    break;

                default:
                    break;
            }
            break;
            
        default:
            break;
    }
}

static void map_access_client_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);
    uint8_t status;
    map_message_type_t msg_type;
    map_message_status_t msg_status;
    uint16_t cid;

    int value_len;
    char value[MAP_MAX_VALUE_LEN];
    memset(value, 0, MAP_MAX_VALUE_LEN);
    bd_addr_t event_addr;

    switch (packet_type){
        case HCI_EVENT_PACKET:
            switch (hci_event_packet_get_type(packet)) {
                
                case HCI_EVENT_MAP_META:
                    switch (hci_event_map_meta_get_subevent_code(packet)){
                        case MAP_ACCESS_CLIENT_SUBEVENT_CONNECTION_OPENED:
                            status = map_access_client_subevent_connection_opened_get_status(packet);
                            if (status){
                                btprintf("[!] Connection failed, status 0x%02x\n", status);
                            } else {
                                btprintf("[+] Connected map_cid %u\n", map_access_client_subevent_connection_opened_get_map_cid(packet));
                            }
                            break;
                        case MAP_ACCESS_CLIENT_SUBEVENT_CONNECTION_CLOSED:
                            cid = map_access_client_subevent_connection_closed_get_map_cid(packet);
                            if (cid == map_mas_0_cid){
                                btprintf("[+] Connection MAS #0 closed\n");
                                map_mas_0_cid = 0;
                            }
                            if (cid == map_mas_1_cid){
                                btprintf("[+] Connection MAS #1 closed\n");
                                map_mas_1_cid = 0;
                            }
                            break;
                        case MAP_ACCESS_CLIENT_SUBEVENT_OPERATION_COMPLETED:
                            btprintf("\n");
                            btprintf("[+] Operation complete, mas_cid %u\n", map_access_client_subevent_operation_completed_get_map_cid(packet));
                            // enable/disable notification for all/both MAS
                            switch (map_mas_instance_id){
                                case 0:
                                    switch (map_mce_state){
                                        case MCE_DEMO_NOTIFICATION_ENABLE:
                                            mce_demo_select_mas_instance(1);
                                            status = map_access_client_set_notifications(auto_map_cid, true);
                                            btprintf("[+] Enable notifications map_cid %u, status 0x%02x\n", auto_map_cid, status);
                                            break;
                                        case MCE_DEMO_NOTIFICATION_DISABLE:
                                            mce_demo_select_mas_instance(1);
                                            status = map_access_client_set_notifications(auto_map_cid, false);
                                            btprintf("[+] Disable notifications map_cid %u, status 0x%02x\n", auto_map_cid, status);
                                            break;
                                        default:
                                            break;
                                    }
                                    break;
                                case 1:
                                    map_mce_state = MCE_DEMO_IDLE;
                                    break;
                                default:
                                    btstack_unreachable();
                                    break;
                            }
                            break;
                        case MAP_ACCESS_CLIENT_SUBEVENT_FOLDER_LISTING_ITEM:
                            value_len = btstack_min(map_access_client_subevent_folder_listing_item_get_name_len(packet), MAP_MAX_VALUE_LEN);
                            memcpy(value, map_access_client_subevent_folder_listing_item_get_name(packet), value_len);
                            btprintf("Folder \'%s\'\n", value);
                            break;
                        case MAP_ACCESS_CLIENT_SUBEVENT_MESSAGE_LISTING_ITEM:
                            msg_type = map_access_client_subevent_message_listing_item_get_type (packet);
                            msg_status = map_access_client_subevent_message_listing_item_get_read (packet);
                            memcpy((uint8_t *) message_handle, map_access_client_subevent_message_listing_item_get_handle(packet), MAP_MESSAGE_HANDLE_SIZE);
                            memcpy((uint8_t *) message_handles[msg_type], message_handle, MAP_MESSAGE_HANDLE_SIZE);
                            map_access_client_subevent_message_listing_item_get_conversation_id(packet, conv_id);
                            memcpy((uint8_t*)conv_ids[msg_type], conv_id, MAP_CONVERSATION_ID_SIZE);
                            memcpy(datetime, map_access_client_subevent_message_listing_item_get_datetime(packet), sizeof(map_mse_time_t));
                            btprintf("%s, %s, %s msghdl: ",
                                   msg_type == MAP_MESSAGE_TYPE_EMAIL    ? "email   " :
                                   msg_type == MAP_MESSAGE_TYPE_SMS_GSM  ? "sms_gsm " :
                                   msg_type == MAP_MESSAGE_TYPE_SMS_CDMA ? "sms_cdma" :
                                   msg_type == MAP_MESSAGE_TYPE_MMS      ? "mms     " :
                                   msg_type == MAP_MESSAGE_TYPE_IM       ? "im      " :
                                   "unknown type",
                                   msg_status == MAP_MESSAGE_STATUS_UNREAD ? "unread" :
                                   msg_status == MAP_MESSAGE_STATUS_READ   ? "read  " :
                                   "unknown status",
                                   datetime);
                            printf_hexdump((uint8_t *) message_handle, MAP_MESSAGE_HANDLE_SIZE);
                            btprintf("convid: ");
                            printf_hexdump((uint8_t*)conv_id, MAP_CONVERSATION_ID_SIZE);
                            break;
                        case MAP_ACCESS_CLIENT_SUBEVENT_CONVERSATION_LISTING_ITEM:
                            memcpy((uint8_t *) conv_id, map_access_client_subevent_conversation_listing_item_get_id(packet), MAP_CONVERSATION_ID_SIZE);
                            btprintf ("Conversation: ");
                            printf_hexdump((uint8_t *) conv_id, MAP_CONVERSATION_ID_SIZE);
                            break;
                        case MAP_ACCESS_CLIENT_SUBEVENT_PARSING_DONE:
                            break;
                        default:
                            break;
                    }
                    break;
                default:
                    break;
            }
            break;

        case MAP_DATA_PACKET:
            btprintf("MAP_DATA_PACKET (%u bytes)", size);
            printf_hexdump(packet, size);
            log_debug_hexdump(packet, size);
            break;
            
        default:
            break;
    }
}
#endif

static void map_notification_server_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    switch (packet_type){
        case HCI_EVENT_PACKET:
            switch (hci_event_packet_get_type(packet)) {
                case HCI_EVENT_MAP_META:
                    switch (hci_event_map_meta_get_subevent_code(packet)){
                        case MAP_NOTIFICATION_SERVER_SUBEVENT_CONNECTION_OPENED:
                            mns_cid = map_notification_server_subevent_connection_opened_get_map_cid(packet);
                            btprintf("MNS Client connected, mns_cid 0x04%x\n", mns_cid);
                            break;
                        case MAP_NOTIFICATION_SERVER_SUBEVENT_CONNECTION_CLOSED:
                            btprintf("MNS Client disconnected, mns_cid 0x04%x\n", mns_cid);
                            mns_cid = 0;
                            break;
                        case MAP_NOTIFICATION_SERVER_SUBEVENT_NOTIFICATION_EVENT:
                            btprintf("Notification!\n");
                            break;
                        default:
                            btprintf ("unknown map meta event %d\n", hci_event_map_meta_get_subevent_code(packet));
                            break;
                    }
                    break;
                default:
                    break;
            }
            break;

        case MAP_DATA_PACKET:
            btprintf("MAP_DATA_PACKET (%u bytes)", size);
            printf_hexdump(packet, size);
            log_debug_hexdump(packet, size);
            break;
        default:
            btprintf ("unknown event of type %d\n", packet_type);
            break;
    }
}

int btstack_main(int argc, const char * argv[]);
int btstack_main(int argc, const char * argv[]){

    (void)argc;
    (void)argv;

    // init L2CAP
    l2cap_init();

    // init RFCOM
    rfcomm_init();

    // init SDP Server
    sdp_init();

    // init GOEP Client
    goep_client_init();

    // init GOEP Server
    goep_server_init();

    // register for HCI events
    hci_event_callback_registration.callback = &hci_packet_handler;
    hci_add_event_handler(&hci_event_callback_registration);

    sscanf_bd_addr(remote_addr_string, remote_addr);

    // setup MAP Notification Server

    // init MAP Access Client
    map_access_client_init();
    map_message_type_t supported_message_types = MAP_MESSAGE_TYPE_SMS_GSM;
    uint32_t supported_features = 0x7FFFFF;
    memset(map_message_notification_service_buffer, 0, sizeof(map_message_notification_service_buffer));
    map_util_create_notification_service_sdp_record(map_message_notification_service_buffer,
                                                    sdp_create_service_record_handle(),
                                                    1,
                                                    MNS_SERVER_RFCOMM_CHANNEL_NR,
                                                    MNS_SERVER_GOEP_PSM,
                                                    supported_message_types,
                                                    supported_features,
                                                    name);
    sdp_register_service(map_message_notification_service_buffer);
    map_notification_server_init(map_notification_server_packet_handler, MNS_SERVER_RFCOMM_CHANNEL_NR,  MNS_SERVER_GOEP_PSM, 0xffff);

#ifdef HAVE_BTSTACK_STDIN
    btstack_stdin_setup(stdin_process);
#endif    

    // turn on!
    hci_power_control(HCI_POWER_ON);

    return 0;
}
/* EXAMPLE_END */
