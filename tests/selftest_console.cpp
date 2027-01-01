#include "request_parser.h"
#include <cassert>
#include <string>
#include <vector>
#include <iostream>
using esphome::shs_selftest::RequestParser;
int main() {
  RequestParser p;
  uint32_t t=0;
  size_t invoked=0;
  std::vector<std::string> frames;
  auto feed=[&](std::string s){
    for(auto b:s) p.feed(b, ++t, [&](){invoked++;},
     [&](const uint8_t* d,size_t n){frames.emplace_back(reinterpret_cast<const char*>(d),n);});
  };
  auto cmd=std::string("SHS_TEST/1 start ");
  feed("");feed("\n");feed("SHS_TEST/1 {\"type\":\"begin\"}\n");
  feed("SHS_TEST/1 capabilities bla\nSHS_TEST/1 led_test test\n");
  feed(cmd+"\n"+cmd+std::string(33,'F')+"\n"+cmd+"a b\n");
  feed(cmd+std::string(900,'a')+"\n");
  feed(cmd+"ab");t+=1100;feed("cd\n");
  assert(!invoked && frames.empty());
  for(int n=0;n<256;n++) {
    auto payload=cmd+"in_credential\n";
    payload.resize(n,'\xff');
    const auto frame=std::string("IMPROV\1\3",8)+char(n)+payload+char(99);
    feed(frame+"\n");
    assert(frames.size()==size_t(n+1) && frames.back()==frame && !invoked);
  }
  std::string nonce(32,'b');
  feed(cmd+nonce+"\r\n");assert(invoked==1);
  for(unsigned i=0;i<64;i++){t+=610;feed(cmd+nonce+"\n");}
  assert(invoked==1);
  feed(cmd+"test_2-3\n");assert(invoked==2);
  t=0xfffffff0;feed(cmd+"abcdef\n");assert(invoked==3);
  feed("IMPROV");t+=2000;feed(cmd+"manual\n");assert(invoked==4);
  std::cout<<"OK 256 Improv lengths, long lines, split and stale commands, retries, distinct requests, wraparound\n";
}
