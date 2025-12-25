#include <iostream>
#include <vector>
#include <unordered_map>
#include <memory>
#include <optional>
#include <chrono>
#include <algorithm>
#include <string>

using namespace std;
using TimePoint = chrono::system_clock::time_point;

// Enum for user responses to events
enum class UserResponse {
    NOT_RESPONDED,
    ACCEPTED,
    DECLINED,
    TENTATIVE
};

// Forward declaration
class Event;

// ----------------- Domain Entity: User -----------------
class User {
public:
    int id;
    string name;

    User(int id_, const string& name_) : id(id_), name(name_) {}
};

// ----------------- Domain Entity: Event -----------------
class Event {
private:
    // Enforce invariant: start < end
    void validateTime(const TimePoint& start_, const TimePoint& end_) {
        if (end_ <= start_) {
            throw invalid_argument("Event end time must be after start time");
        }
    }

public:
    int id;
    string description;
    TimePoint start;
    TimePoint end;
    int createdBy; // User ID of creator
    vector<int> participants; // User IDs
    unordered_map<int, UserResponse> responses; // UserID -> response

    // Constructor
    Event(int id_, const string& desc, TimePoint start_, TimePoint end_, int creator, const vector<int>& users)
        : id(id_), description(desc), start(start_), end(end_), createdBy(creator), participants(users)
    {
        validateTime(start, end);
        for (int uid : users) {
            responses[uid] = UserResponse::NOT_RESPONDED;
        }
    }

    // Update event times
    void updateTime(const TimePoint& newStart, const TimePoint& newEnd) {
        validateTime(newStart, newEnd);
        start = newStart;
        end = newEnd;
    }

    // Update description
    void updateDescription(const string& newDesc) {
        description = newDesc;
    }

    // Record a user response
    void respond(int userId, UserResponse response) {
        if (responses.find(userId) != responses.end()) {
            responses[userId] = response;
        } else {
            throw invalid_argument("User not invited to this event");
        }
    }
};

// ----------------- Notification Service -----------------
class ISubscriber {
public:
    virtual void notifyConflict(int eventId, int userId) = 0;
    virtual ~ISubscriber() = default;
};

class NotificationService {
private:
    vector<ISubscriber*> subscribers;
public:
    void subscribe(ISubscriber* user) {
        subscribers.push_back(user);
    }

    void notifyAll(int eventId, int userId) {
        for (auto sub : subscribers) {
            sub->notifyConflict(eventId, userId);
        }
    }
};

// ----------------- Service: EventService -----------------
class EventService {
private:
    int nextEventId = 1;
    unordered_map<int, unique_ptr<Event>> events; // Event ID -> Event
    NotificationService* notificationService;

public:
    EventService(NotificationService* notifSvc = nullptr)
        : notificationService(notifSvc) {}

    // Create event
    Event* createEvent(const string& description, TimePoint start, TimePoint end, int creatorId, const vector<int>& users) {
        auto event = make_unique<Event>(nextEventId, description, start, end, creatorId, users);
        Event* ptr = event.get();
        events[nextEventId++] = move(event);

        // Example: Notify conflicts (simplified)
        if (notificationService) {
            for (int uid : users) {
                // Here we could check overlapping events for the user
                notificationService->notifyAll(ptr->id, uid);
            }
        }

        return ptr;
    }

    // Update event
    void updateEvent(int eventId, TimePoint newStart, TimePoint newEnd) {
        if (events.find(eventId) != events.end()) {
            events[eventId]->updateTime(newStart, newEnd);
        } else {
            throw invalid_argument("Event not found");
        }
    }

    // Delete event
    void deleteEvent(int eventId) {
        events.erase(eventId);
    }

    // Fetch events for a user within a time range
    vector<Event*> getEventsForUser(int userId, TimePoint from, TimePoint to) {
        vector<Event*> result;
        for (auto& [id, event] : events) {
            if (find(event->participants.begin(), event->participants.end(), userId) != event->participants.end()) {
                if (event->start >= from && event->end <= to) {
                    result.push_back(event.get());
                }
            }
        }
        return result;
    }
};

// ----------------- Application Layer: CalendarService -----------------
class CalendarService {
private:
    EventService& eventService;

public:
    CalendarService(EventService& es) : eventService(es) {}

    Event* createEvent(int userId, const string& desc, TimePoint start, TimePoint end, const vector<int>& participants) {
        // Permission checks could be added here
        return eventService.createEvent(desc, start, end, userId, participants);
    }

    void updateEvent(int userId, int eventId, TimePoint newStart, TimePoint newEnd) {
        // Permission checks could be added here
        eventService.updateEvent(eventId, newStart, newEnd);
    }

    void deleteEvent(int userId, int eventId) {
        // Permission checks could be added here
        eventService.deleteEvent(eventId);
    }

    vector<Event*> getEventsForUser(int userId, TimePoint from, TimePoint to) {
        return eventService.getEventsForUser(userId, from, to);
    }
};

// ----------------- Example Subscriber: SimpleUser -----------------
class SimpleUser : public ISubscriber {
public:
    int id;
    SimpleUser(int uid) : id(uid) {}
    void notifyConflict(int eventId, int userId) override {
        cout << "User " << userId << " notified of potential conflict for Event " << eventId << endl;
    }
};

// ----------------- Main (example usage) -----------------
int main() {
    NotificationService notifService;
    EventService eventService(&notifService);
    CalendarService calendarService(eventService);

    SimpleUser u1(1);
    SimpleUser u2(2);
    notifService.subscribe(&u1);
    notifService.subscribe(&u2);

    auto now = chrono::system_clock::now();
    auto later = now + chrono::hours(1);

    vector<int> participants = {1, 2};
    Event* ev = calendarService.createEvent(1, "Team Meeting", now, later, participants);

    // Responding to event
    ev->respond(1, UserResponse::ACCEPTED);
    ev->respond(2, UserResponse::TENTATIVE);

    // Print example
    for (auto e : calendarService.getEventsForUser(1, now - chrono::hours(1), later + chrono::hours(1))) {
        cout << "Event ID: " << e->id << ", Description: " << e->description << endl;
    }

    return 0;
}

/*
KEY PRINCIPLE HIGHLIGHTED:
------------------------------------
Domain entities (Event, User) only manage their own state and enforce invariants.
Entities do NOT call services (EventService/NotificationService) directly.
All orchestration, validation, permission checks, and notifications are handled by service/application layer (EventService & CalendarService).

This ensures:
1. Clear separation of responsibilities.
2. Entities remain pure and testable.
3. Easier extensibility for features like recurring events, shared calendars, or notifications.
*/
