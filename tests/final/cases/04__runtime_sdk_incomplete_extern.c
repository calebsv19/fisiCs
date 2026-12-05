struct Record;
union Choice;
extern struct Record record;
extern union Choice choice;
void *record_address(void) { return &record; }
void *choice_address(void) { extern union Choice choice; return &choice; }
struct Record { long value; };
union Choice { long value; double other; };
struct Record record = { 37 };
union Choice choice = { 41 };
int main(void) {
 return record_address() != &record || choice_address() != &choice || record.value != 37 || choice.value != 41;
}
