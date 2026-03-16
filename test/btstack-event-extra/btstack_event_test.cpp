#include "CppUTest/TestHarness.h"
#include "CppUTest/CommandLineTestRunner.h"

#include "btstack_defines.h"
#include "btstack_event.h"

TEST_GROUP(btstack_event){
    void setup(void){
    }
    void teardown(void){
    }
};

TEST(btstack_event, leaudio_tbs_client_bearer_list_current_calls){
    const uint8_t event[] = {
        HCI_EVENT_LEAUDIO_META, 0x0e, LEAUDIO_SUBEVENT_TBS_CLIENT_BEARER_LIST_CURRENT_CALLS,
        0x34, 0x12,
        0x05, 0x01, 0x02, 0x03, 0x41, 0x42,
        0x04, 0x09, 0x08, 0x07, 0x99
    };

    CHECK_EQUAL(LEAUDIO_SUBEVENT_TBS_CLIENT_BEARER_LIST_CURRENT_CALLS, hci_event_leaudio_meta_get_subevent_code(event));
    CHECK_EQUAL(0x1234, leaudio_subevent_tbs_client_bearer_list_current_calls_get_tbs_cid(event));

    btstack_event_iterator_t iter;
    leaudio_subevent_tbs_client_bearer_list_current_calls_list_init(&iter, event);
    CHECK(leaudio_subevent_tbs_client_bearer_list_current_calls_list_has_next(&iter));

    CHECK_EQUAL(5, leaudio_subevent_tbs_client_bearer_list_current_calls_get_list_item_length(&iter));
    CHECK_EQUAL(1, leaudio_subevent_tbs_client_bearer_list_current_calls_get_list_item_call_index(&iter));
    CHECK_EQUAL(2, leaudio_subevent_tbs_client_bearer_list_current_calls_get_list_item_state(&iter));
    CHECK_EQUAL(3, leaudio_subevent_tbs_client_bearer_list_current_calls_get_list_item_flags(&iter));
    const uint8_t * uri = leaudio_subevent_tbs_client_bearer_list_current_calls_get_list_item_uri(&iter);
    const uint8_t expected_uri_1[] = { 0x41, 0x42 };
    MEMCMP_EQUAL(expected_uri_1, uri, sizeof(expected_uri_1));

    leaudio_subevent_tbs_client_bearer_list_current_calls_list_next(&iter);
    CHECK(leaudio_subevent_tbs_client_bearer_list_current_calls_list_has_next(&iter));

    CHECK_EQUAL(4, leaudio_subevent_tbs_client_bearer_list_current_calls_get_list_item_length(&iter));
    CHECK_EQUAL(9, leaudio_subevent_tbs_client_bearer_list_current_calls_get_list_item_call_index(&iter));
    CHECK_EQUAL(8, leaudio_subevent_tbs_client_bearer_list_current_calls_get_list_item_state(&iter));
    CHECK_EQUAL(7, leaudio_subevent_tbs_client_bearer_list_current_calls_get_list_item_flags(&iter));
    uri = leaudio_subevent_tbs_client_bearer_list_current_calls_get_list_item_uri(&iter);
    CHECK_EQUAL(0x99, uri[0]);

    leaudio_subevent_tbs_client_bearer_list_current_calls_list_next(&iter);
    CHECK_FALSE(leaudio_subevent_tbs_client_bearer_list_current_calls_list_has_next(&iter));
}

TEST(btstack_event, leaudio_tbs_client_call_state){
    const uint8_t event[] = {
        HCI_EVENT_LEAUDIO_META, 0x09, LEAUDIO_SUBEVENT_TBS_CLIENT_CALL_STATE,
        0x78, 0x56,
        0x01, 0x02, 0x03,
        0x04, 0x05, 0x06
    };

    CHECK_EQUAL(LEAUDIO_SUBEVENT_TBS_CLIENT_CALL_STATE, hci_event_leaudio_meta_get_subevent_code(event));
    CHECK_EQUAL(0x5678, leaudio_subevent_tbs_client_call_state_get_tbs_cid(event));

    btstack_event_iterator_t iter;
    leaudio_subevent_tbs_client_call_state_list_init(&iter, event);
    CHECK(leaudio_subevent_tbs_client_call_state_list_has_next(&iter));

    CHECK_EQUAL(1, leaudio_subevent_tbs_client_call_state_get_list_item_call_index(&iter));
    CHECK_EQUAL(2, leaudio_subevent_tbs_client_call_state_get_list_item_call_state(&iter));
    CHECK_EQUAL(3, leaudio_subevent_tbs_client_call_state_get_list_item_flags(&iter));

    leaudio_subevent_tbs_client_call_state_list_next(&iter);
    CHECK(leaudio_subevent_tbs_client_call_state_list_has_next(&iter));

    CHECK_EQUAL(4, leaudio_subevent_tbs_client_call_state_get_list_item_call_index(&iter));
    CHECK_EQUAL(5, leaudio_subevent_tbs_client_call_state_get_list_item_call_state(&iter));
    CHECK_EQUAL(6, leaudio_subevent_tbs_client_call_state_get_list_item_flags(&iter));

    leaudio_subevent_tbs_client_call_state_list_next(&iter);
    CHECK_FALSE(leaudio_subevent_tbs_client_call_state_list_has_next(&iter));
}

int main (int argc, const char * argv[]){
    return CommandLineTestRunner::RunAllTests(argc, argv);
}
