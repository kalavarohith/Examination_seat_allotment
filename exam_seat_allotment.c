/*
 * EXAMINATION SEAT ALLOTMENT SYSTEM
 * ---------------------------------
 * A menu-driven C project for a college examination cell.
 *
 * Features:
 *   1. Add students (roll no, name, branch, subject code)
 *   2. Add examination rooms (rows x columns)
 *   3. Auto-allot seats using an anti-malpractice rule:
 *        a student is never seated next to (left) or behind (front)
 *        a student writing the same subject, whenever it is possible.
 *   4. Display room-wise seating plan
 *   5. Search a student's seat by roll number (hall ticket lookup)
 *   6. List students who could not be seated
 *   7. Save / load data from a file
 *
 * Compile : gcc exam_seat_allotment.c -o exam_seat
 * Run     : ./exam_seat
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_STUDENTS 500
#define MAX_ROOMS    20
#define MAX_ROWS     15
#define MAX_COLS     10
#define MAX_SUBJECTS 30
#define DATA_FILE    "exam_data.dat"

typedef struct {
    int  roll;
    char name[40];
    char branch[10];
    char subject[10];
    int  subjIdx;      /* index in the subject table */
    int  allotted;     /* 0 = no, 1 = yes */
    int  room;         /* index into rooms[] */
    int  row, col;
} Student;

typedef struct {
    int roomNo;
    int rows, cols;
    int grid[MAX_ROWS][MAX_COLS];   /* student index or -1 if empty */
} Room;

Student students[MAX_STUDENTS];
Room    rooms[MAX_ROOMS];
int     studentCount = 0, roomCount = 0;

char subjList[MAX_SUBJECTS][10];
int  subjRem[MAX_SUBJECTS];         /* students of subject still unseated */
int  subjCount = 0;

/* ---------- helpers ---------- */

void flushInput(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

int readInt(const char *prompt) {
    int v;
    printf("%s", prompt);
    while (scanf("%d", &v) != 1) {
        flushInput();
        printf("Invalid input. %s", prompt);
    }
    flushInput();
    return v;
}

void readStr(const char *prompt, char *dest, int size) {
    printf("%s", prompt);
    if (fgets(dest, size, stdin)) dest[strcspn(dest, "\n")] = '\0';
}

int rollExists(int roll) {
    for (int i = 0; i < studentCount; i++)
        if (students[i].roll == roll) return 1;
    return 0;
}

int roomExists(int no) {
    for (int i = 0; i < roomCount; i++)
        if (rooms[i].roomNo == no) return 1;
    return 0;
}

int totalCapacity(void) {
    int t = 0;
    for (int i = 0; i < roomCount; i++) t += rooms[i].rows * rooms[i].cols;
    return t;
}

/* ---------- data entry ---------- */

void addStudent(void) {
    if (studentCount >= MAX_STUDENTS) {
        printf("Student limit reached!\n");
        return;
    }
    Student s;
    memset(&s, 0, sizeof s);

    s.roll = readInt("Roll number      : ");
    if (rollExists(s.roll)) {
        printf("Roll number already registered.\n");
        return;
    }
    readStr("Name             : ", s.name, sizeof s.name);
    readStr("Branch (e.g. CSE): ", s.branch, sizeof s.branch);
    readStr("Subject code     : ", s.subject, sizeof s.subject);

    s.room = -1;
    students[studentCount++] = s;
    printf("Student added successfully.\n");
}

void addRoom(void) {
    if (roomCount >= MAX_ROOMS) {
        printf("Room limit reached!\n");
        return;
    }
    Room r;
    r.roomNo = readInt("Room number : ");
    if (roomExists(r.roomNo)) {
        printf("Room already exists.\n");
        return;
    }
    r.rows = readInt("Rows        : ");
    r.cols = readInt("Columns     : ");
    if (r.rows < 1 || r.rows > MAX_ROWS || r.cols < 1 || r.cols > MAX_COLS) {
        printf("Rows must be 1-%d and columns 1-%d.\n", MAX_ROWS, MAX_COLS);
        return;
    }
    for (int i = 0; i < MAX_ROWS; i++)
        for (int j = 0; j < MAX_COLS; j++) r.grid[i][j] = -1;

    rooms[roomCount++] = r;
    printf("Room added. Capacity = %d seats.\n", r.rows * r.cols);
}

/* ---------- allotment engine ---------- */

int findSubject(const char *code) {
    for (int i = 0; i < subjCount; i++)
        if (strcmp(subjList[i], code) == 0) return i;
    strcpy(subjList[subjCount], code);
    return subjCount++;
}

void prepareSubjects(void) {
    subjCount = 0;
    memset(subjRem, 0, sizeof subjRem);
    for (int i = 0; i < studentCount; i++) {
        students[i].subjIdx = findSubject(students[i].subject);
        students[i].allotted = 0;
        students[i].room = students[i].row = students[i].col = -1;
        subjRem[students[i].subjIdx]++;
    }
}

/*
 * Pick the best student for seat (r,c) of room rm.
 * Rule 1: subject must differ from left and front neighbours.
 * Rule 2: among valid candidates, choose the one whose subject has
 *         the most students left (keeps subjects well mixed and avoids
 *         ending with a block of one subject).
 * If no valid candidate exists, fall back to any unseated student.
 */
int pickStudent(Room *rm, int r, int c) {
    int leftSubj  = -1, frontSubj = -1;
    if (c > 0 && rm->grid[r][c - 1] != -1) leftSubj  = students[rm->grid[r][c - 1]].subjIdx;
    if (r > 0 && rm->grid[r - 1][c] != -1) frontSubj = students[rm->grid[r - 1][c]].subjIdx;

    int best = -1, bestRem = -1, fallback = -1;
    for (int i = 0; i < studentCount; i++) {
        if (students[i].allotted) continue;
        if (fallback == -1) fallback = i;

        int sj = students[i].subjIdx;
        if (sj == leftSubj || sj == frontSubj) continue;
        if (subjRem[sj] > bestRem) {
            bestRem = subjRem[sj];
            best = i;
        }
    }
    return (best != -1) ? best : fallback;
}

void allotSeats(void) {
    if (studentCount == 0 || roomCount == 0) {
        printf("Add students and rooms first.\n");
        return;
    }
    prepareSubjects();

    int seated = 0;
    for (int k = 0; k < roomCount; k++) {
        Room *rm = &rooms[k];
        for (int i = 0; i < MAX_ROWS; i++)
            for (int j = 0; j < MAX_COLS; j++) rm->grid[i][j] = -1;

        for (int r = 0; r < rm->rows; r++) {
            for (int c = 0; c < rm->cols; c++) {
                int idx = pickStudent(rm, r, c);
                if (idx == -1) goto done;          /* everyone is seated */

                rm->grid[r][c]    = idx;
                students[idx].allotted = 1;
                students[idx].room = k;
                students[idx].row  = r;
                students[idx].col  = c;
                subjRem[students[idx].subjIdx]--;
                seated++;
            }
        }
    }
done:
    printf("\nAllotment complete: %d of %d students seated (capacity %d).\n",
           seated, studentCount, totalCapacity());
    if (seated < studentCount)
        printf("WARNING: %d student(s) have no seat. Add more rooms!\n",
               studentCount - seated);
}

/* ---------- reports ---------- */

void displayRoom(int k) {
    Room *rm = &rooms[k];
    printf("\n================ ROOM %d  (%d x %d) ================\n",
           rm->roomNo, rm->rows, rm->cols);

    printf("%-6s", "");
    for (int c = 0; c < rm->cols; c++) printf("   Col %-3d  ", c + 1);
    printf("\n");

    for (int r = 0; r < rm->rows; r++) {
        printf("Row %-2d ", r + 1);
        for (int c = 0; c < rm->cols; c++) {
            int idx = rm->grid[r][c];
            if (idx == -1) printf("[   empty   ]");
            else           printf("[%4d|%-6s]", students[idx].roll, students[idx].subject);
        }
        printf("\n");
    }
}

void displayAllRooms(void) {
    if (roomCount == 0) { printf("No rooms defined.\n"); return; }
    for (int k = 0; k < roomCount; k++) displayRoom(k);
}

void searchStudent(void) {
    int roll = readInt("Enter roll number: ");
    for (int i = 0; i < studentCount; i++) {
        if (students[i].roll != roll) continue;

        printf("\n------- HALL TICKET -------\n");
        printf("Roll No : %d\n", students[i].roll);
        printf("Name    : %s\n", students[i].name);
        printf("Branch  : %s\n", students[i].branch);
        printf("Subject : %s\n", students[i].subject);
        if (students[i].allotted)
            printf("Seat    : Room %d, Row %d, Column %d\n",
                   rooms[students[i].room].roomNo,
                   students[i].row + 1, students[i].col + 1);
        else
            printf("Seat    : NOT ALLOTTED YET\n");
        printf("---------------------------\n");
        return;
    }
    printf("No student found with roll number %d.\n", roll);
}

void listUnseated(void) {
    int n = 0;
    printf("\nStudents without seats:\n");
    for (int i = 0; i < studentCount; i++) {
        if (!students[i].allotted) {
            printf("  %d  %-20s %-6s %s\n", students[i].roll,
                   students[i].name, students[i].branch, students[i].subject);
            n++;
        }
    }
    if (n == 0) printf("  None.\n");
}

void exportPlan(void) {
    FILE *fp = fopen("seating_plan.txt", "w");
    if (!fp) { printf("Cannot create seating_plan.txt\n"); return; }

    fprintf(fp, "EXAMINATION SEATING PLAN\n========================\n\n");
    for (int k = 0; k < roomCount; k++) {
        fprintf(fp, "Room %d\n", rooms[k].roomNo);
        for (int r = 0; r < rooms[k].rows; r++)
            for (int c = 0; c < rooms[k].cols; c++) {
                int idx = rooms[k].grid[r][c];
                if (idx != -1)
                    fprintf(fp, "  R%d-C%d  %d  %-20s %s\n", r + 1, c + 1,
                            students[idx].roll, students[idx].name,
                            students[idx].subject);
            }
        fprintf(fp, "\n");
    }
    fclose(fp);
    printf("Seating plan exported to seating_plan.txt\n");
}

/* ---------- persistence ---------- */

void saveData(void) {
    FILE *fp = fopen(DATA_FILE, "wb");
    if (!fp) { printf("Unable to save data.\n"); return; }
    fwrite(&studentCount, sizeof(int), 1, fp);
    fwrite(students, sizeof(Student), studentCount, fp);
    fwrite(&roomCount, sizeof(int), 1, fp);
    fwrite(rooms, sizeof(Room), roomCount, fp);
    fclose(fp);
    printf("Data saved to %s\n", DATA_FILE);
}

void loadData(void) {
    FILE *fp = fopen(DATA_FILE, "rb");
    if (!fp) return;   /* first run: nothing to load */
    if (fread(&studentCount, sizeof(int), 1, fp) == 1 &&
        studentCount <= MAX_STUDENTS &&
        fread(students, sizeof(Student), studentCount, fp) == (size_t)studentCount &&
        fread(&roomCount, sizeof(int), 1, fp) == 1 &&
        roomCount <= MAX_ROOMS &&
        fread(rooms, sizeof(Room), roomCount, fp) == (size_t)roomCount) {
        printf("Loaded %d students and %d rooms from %s\n",
               studentCount, roomCount, DATA_FILE);
    } else {
        studentCount = roomCount = 0;
        printf("Data file corrupted; starting fresh.\n");
    }
    fclose(fp);
}

/* ---------- main ---------- */

int main(void) {
    loadData();
    int choice;

    do {
        printf("\n===== EXAMINATION SEAT ALLOTMENT SYSTEM =====\n");
        printf(" 1. Add student\n");
        printf(" 2. Add examination room\n");
        printf(" 3. Allot seats automatically\n");
        printf(" 4. Display room-wise seating plan\n");
        printf(" 5. Search student seat (hall ticket)\n");
        printf(" 6. List students without seats\n");
        printf(" 7. Export seating plan to text file\n");
        printf(" 8. Save data\n");
        printf(" 0. Exit\n");
        printf("Students: %d | Rooms: %d | Capacity: %d\n",
               studentCount, roomCount, totalCapacity());
        choice = readInt("Enter choice: ");

        switch (choice) {
            case 1: addStudent();       break;
            case 2: addRoom();          break;
            case 3: allotSeats();       break;
            case 4: displayAllRooms();  break;
            case 5: searchStudent();    break;
            case 6: listUnseated();     break;
            case 7: exportPlan();       break;
            case 8: saveData();         break;
            case 0: saveData();
                    printf("Goodbye!\n"); break;
            default: printf("Invalid choice.\n");
        }
    } while (choice != 0);

    return 0;
}
