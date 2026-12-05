#include <stdlib.h>
#include <stdio.h>
#include "harness/unity.h"
#include "../src/lab.h"


// ANSI Color Formatting Escape Codes
#define RED     "\x1b[31m"
#define GREEN   "\x1b[32m"
#define YELLOW  "\x1b[33m"
#define BLUE    "\x1b[34m"
#define MAGENTA "\x1b[35m"
#define CYAN    "\x1b[36m"

//Bold Color Variants
#define BOLD_RED     "\033[1;31m"
#define BOLD_GREEN   "\033[1;32m"
#define BOLD_YELLOW  "\033[1;33m"
#define BOLD_BLUE    "\033[1;34m"
#define BOLD_MAGENTA "\033[1;35m"
#define BOLD_CYAN    "\033[1;36m"

//Reset Color and Text Attributes
#define RESET   "\x1b[0m"

void setUp(void) {
  printf(BOLD_RED "Setting up tests...\n");
}

void tearDown(void) {
  printf(RESET "Tearing down tests...\n");
}

////////////////////////
//    PCap Reading    //
////////////////////////

/**
 * What these tests need to do: 
 *  - Validate the pcap file parser in lab.h for a capture file - based on the format in PCAP_FORMAT.md. 
 *  - Make sure the parser fails gracefully with error reporting in some manner with malformed files like malformed.txt and malformed.pcap.
 *  - Each of the parsers should have helper functions with tests that pull and validate certain parts of the header
 *  - Parse the pcap files
 */

void validatePcapFileHeaderExtract(void) {

}

void validatePcapRecordHeaderExtract(void) {

} 

//////////////////////////
//    Header Parsing    //
//////////////////////////

void validateEthernetHeaderParse(void) {

}

void validateARPHeaderParse(void) {

}

void validateIPv4HeaderParse(void) {

}

void validateTCPHeaderParse(void) {

}

void validateUDPHeaderParse(void) {

}

//////////////////////////////////
//    Decoding And Reporting    //
//////////////////////////////////



////////////////////////////
//    UNITY main runner   //
////////////////////////////

int main(void) {
  UNITY_BEGIN();
  printf(BOLD_BLUE "------------------------------------------" RESET);
  printf(BOLD_BLUE "P4 Wireshark Pcap Packet Processing Tests:" RESET);
  printf(BOLD_BLUE "------------------------------------------" RESET);
  RUN_TEST(validatePcapFileHeaderExtract);
  RUN_TEST(validatePcapRecordHeaderExtract);
  RUN_TEST(validateEthernetHeaderParse);
  RUN_TEST(validateARPHeaderParse);
  RUN_TEST(validateIPv4HeaderParse);
  RUN_TEST(validateTCPHeaderParse);
  RUN_TEST(validateUDPHeaderParse);
  return UNITY_END();
}
