#include <iostream>
#include <string>
#include <forward_list>

class Observer{
    public:
        explicit Observer(std::string name): mName(name){

        }
        void onNotify(){
            std::cout<< mName << " says Hello!\n";
        }
    private:
        std::string mName;
};

class Subject{
    public:
        void addObserver(Observer* observer){
            mObservers.push_front(observer);
        }
        void removeObserver(Observer* observer){
            mObservers.remove(observer);
        }
        void notifyAll(){
            for(auto& o: mObservers){
                o->onNotify();
            }
        }
    private:
        std::forward_list<Observer*> mObservers; // Singly linked list (can be any other container )
};

int main(){
    Subject subject;
    Observer observer1("Observer-1");
    Observer observer2("Observer-2");
    Observer observer3("Observer-3");

    subject.addObserver(&observer1);
    subject.addObserver(&observer2);
    subject.addObserver(&observer3);

    subject.notifyAll();

    subject.removeObserver(&observer2);
    std::cout<<"=======================\n";

    subject.notifyAll();


    return 0;
}