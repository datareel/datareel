// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_database/infohog/testprog.cpp
// Produced By: DataReel Software Development Team
// File Creation Date: 11/30/2026
// Date Last Modified: 11/30/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- // 
// ------------- Program Description and Details ------------- // 
// ----------------------------------------------------------- // 
/*
This library is free software; you can redistribute it and/or 
modify it under the terms of the GNU Lesser General Public 
License as published by the Free Software Foundation; either
version 3 of the License, or (at your option) any later version. 
  
This library is distributed in the hope that it will be useful, 
but WITHOUT ANY WARRANTY; without even the implied warranty of 
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU 
Lesser General Public License for more details.
 
You should have received a copy of the GNU Lesser General Public
License along with this library. If not, see
<https://www.gnu.org/licenses/>.
 
Modern equivalent of the InfoHog contact database demo. InfoHog and POD
stay (the record and file format); the code around them moves to
C++17:

- Text members are read back as std::optional<std::string>, so a
  missing member is not the same as an empty one.
- The key is filled from a std::string_view and checked at compile time
  to be trivially copyable (it is stored as raw bytes in the index).
- The contacts to add are a std::vector of a struct, walked with a
  range-for and a structured binding.
- Functions return bool or std::optional instead of 0/-1 codes.
- std::filesystem::path names the files.
*/
// ----------------------------------------------------------- // 
#include <cstring>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "infohog.h"

struct ContactName {                    // Raw bytes in the index
  char name[64];
  ContactName() { std::memset(name, 0, sizeof name); }
  ContactName(std::string_view s) : ContactName() {
    s.copy(name, std::min(s.size(), sizeof name - 1));
  }
  int operator==(const ContactName &o) const { return std::strcmp(name, o.name) == 0; }
  int operator<(const ContactName &o) const { return std::strcmp(name, o.name) < 0; }
  int operator>(const ContactName &o) const { return std::strcmp(name, o.name) > 0; }
};
static_assert(std::is_trivially_copyable_v<ContactName>);

using Contact = InfoHog<ContactName>;
using ContactKey = InfoHogKey<ContactName>;
enum Member : unsigned { NAME = 0, EMAIL = 1, PHONE = 2, NOTES = 3, NUM_MEMBERS = 4 };

void set_text(Contact &c, Member m, std::string_view s)
{
  std::string copy(s);                    // SetMember() needs the null
  c.SetMember(copy.c_str(), unsigned(copy.size() + 1), m);
}

std::optional<std::string> get_text(Contact &c, Member m)
{
  const char *p = reinterpret_cast<const char *>(c.GetMember(m)); // Bytes
  unsigned len = c.GetMemberLen(m);
  if(!p || len == 0) return std::nullopt;
  return std::string(p, strnlen(p, len));
}

bool open_pod(POD &pod, const std::filesystem::path &data, const std::filesystem::path &index)
{
  ContactKey key_type;
  gxDatabaseError err = pod.Open(data.string().c_str(), index.string().c_str(), key_type,
                                 InfoHogNodeOrder, gxDBASE_READWRITE,
                                 InfoHogUseIndexFile, InfoHogStaticArea, InfoHogNumTrees);
  if(err != gxDBASE_NO_ERROR)
    std::cout << "Cannot open the database: " << gxDatabaseExceptionMessage(err) << "\n";
  return err == gxDBASE_NO_ERROR;
}

struct NewContact { std::string_view name, email, phone, notes; };

bool add_contact(POD &pod, const NewContact &n)
{
  Contact c(&pod, ContactName(n.name), NUM_MEMBERS);
  set_text(c, EMAIL, n.email);
  set_text(c, PHONE, n.phone);
  set_text(c, NOTES, n.notes);
  if(c.FindObject()) {
    std::cout << "Not added, " << n.name << " is already in the database\n";
    return false;
  }
  if(!c.WriteObject(0)) { std::cout << "Could not add " << n.name << "\n"; return false; }
  std::cout << "Added " << n.name << "\n";
  return true;
}

bool find_contact(POD &pod, std::string_view name, Contact &c)
{
  Contact probe(&pod, ContactName(name), NUM_MEMBERS);
  return probe.FindObject() && c.ReadObject(probe.ObjectAddress());
}

void list_contacts(POD &pod)
{
  ContactKey key, compare_key;
  gxBtree *btx = pod.Index();
  std::cout << "Contacts in key order:\n";
  for(bool ok = btx->FindFirst(key); ok; ok = btx->FindNext(key, compare_key)) {
    Contact c(&pod, NUM_MEMBERS);
    if(c.ReadObject(key.ObjectID()))
      std::cout << "  " << key.ObjectName().name << " <"
                << get_text(c, EMAIL).value_or("?") << "> "
                << get_text(c, PHONE).value_or("?") << "\n";
  }
}

int main(int argc, char **argv)
{
  namespace fs = std::filesystem;
  const fs::path data = argc > 1 ? argv[1] : "modern_contacts.ihd";
  const fs::path index = argc > 2 ? argv[2] : "modern_contacts.ihx";
  const std::string notes = "Support team lead since 2026";
  std::optional<std::string> saved;
  {
    POD pod;
    if(!open_pod(pod, data, index)) return 1;
    const std::vector<NewContact> contacts = {
      {"Carol Smith", "carol@example.com", "555-0103", "Sales"},
      {"Alice Jones", "alice@example.com", "555-0101", "Engineering"},
      {"Bob Brown", "bob@example.com", "555-0102", "Support"},
      {"Alice Jones", "alice2@example.com", "555-0199", "Duplicate"}};
    for(const auto &c : contacts) add_contact(pod, c);
    list_contacts(pod);

    Contact c(&pod, NUM_MEMBERS);
    if(!find_contact(pod, "Bob Brown", c)) { std::cout << "Bob Brown not found\n"; return 1; }
    std::cout << "Found Bob Brown: notes = " << get_text(c, NOTES).value_or("") << "\n";
    if(!c.ChangeMember(notes.c_str(), unsigned(notes.size() + 1), NOTES)) return 1;

    Contact del(&pod, ContactName("Carol Smith"), NUM_MEMBERS);
    if(del.FindObject() && del.DeleteObject()) std::cout << "Deleted Carol Smith\n";
    list_contacts(pod);
  } // ~POD() closes the files

  std::cout << "Reopening the database\n";
  {
    POD pod;
    if(!open_pod(pod, data, index)) return 1;
    Contact again(&pod, NUM_MEMBERS);
    if(find_contact(pod, "Bob Brown", again)) saved = get_text(again, NOTES);
    std::cout << "Bob Brown's notes: " << saved.value_or("(missing)") << "\n";
    list_contacts(pod);
  }
  if(argc <= 1) { fs::remove(data); fs::remove(index); }
  return saved == notes ? 0 : 1;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
