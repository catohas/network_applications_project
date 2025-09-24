- [ ] help message and help flag handling
- [ ] add noexcept to appropriate methods
- [ ] remove unnecessary header imports
- [ ] get rid of std::format, probably a good idea
- [ ] split up private/public implementations of icmp_socket into different files
- [ ] pid % 65535

- ipv6 differences:
- different icmp code/type
- different checksum
- different ip header, 40 bytes instead of 20

- [ ] make listener server print out more info about received packet
- [ ] make up my mind with the checksum function
- [ ] server has to probably expect either v4/v6 icmp messages without prior knowledge
- [ ] remove unused files/functions
- [ ] check assignment for mandatory requirements
- [ ] move methods that do not need to be public to private
- [ ] Makefile instead of CMake
- [ ] add doxygen comments to methods
