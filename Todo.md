- [x] help message and help flag handling
- [x] add noexcept to appropriate methods
- [x] remove unnecessary header imports
- [x] get rid of std::format, probably a good idea
- [x] split up private/public implementations of icmp_socket into different files
- [x] pid % 65535
- [x] make listener server print out more info about received packet
- [x] make up my mind with the checksum function
- [x] server has to probably expect either v4/v6 icmp messages without prior knowledge
- [x] remove unused files/functions
- [x] move methods that do not need to be public to private
- [x] Makefile instead of CMake
- [x] check how to use noexcept properly
- [x] use std::span properly
- [x] improve receive state machine error handling
- [x] change v6 checksum func to use append_bytes
- [ ] check icmp checksum after receive
- [x] parsed ipv6 header seems wrong (it was)
- [x] trying to send exe by itself seems to cause chunk index error (there was no set delay between packets)
- [ ] add timer for showing how long file transfer took
- [ ] make the ICMP response check make sense
- [x] encrypt file when sending
- [x] if no args provided show help
- [x] packets with wrong magic numbers should be ignored probably
- [x] rename icmp socket to icmp client

## Known limitations

- [ ] No packet loss recovery mechanism (acknowledged in assignment)
- [ ] In-memory buffering (entire file loaded into RAM)
- [ ] No ICMP checksum validation on receive
- [ ] No file transfer timing statistics
- [ ] No graceful SIGINT handling during transfer
- [ ] Hardcoded encryption key (by design per assignment)

## Potential enhancements

- [ ] Add transfer timing and throughput statistics  
- [ ] Implement signal handlers for graceful shutdown
- [ ] Validate received ICMP checksums

## Documentation

secret.1 man page - Complete with all standard sections
isa_protocol.txt - Full protocol specification documented
README.md - Assignment details preserved
Code comments - Doxygen documentation added to headers
Inline comments - Present in complex sections
