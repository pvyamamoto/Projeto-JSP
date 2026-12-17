#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <time.h>
#include <math.h>
#include <float.h>

typedef struct Task{ 
    int operation;
    int machine;
    int duration;
    int jobId;
    int startTime;
    int endTime;
    int sequencia;
} Task;

typedef struct Job{
    int id;
    int numTasks;
    int workRemaining;
    int operationAtual;
    Task* tasks;
} Job;

typedef struct Machine{
    int id;
    int tempoAtual;
    int numTasks;
    Task* tasks;
    int disponivel;
} Machine;

typedef struct Solution{
    int numMachines;
    int numJobs;
    int numTasks;
    int maxMakespan;
    int totalIdletime;
    float mediaFlowtime;
    Machine* machines;
    Job* jobs;
    int tamCaminhoCritico;
    Task* caminhoCritico;
    unsigned int seed;
} Solution;

typedef struct ParTask{
    Task op1;
    Task op2;
} ParTask;

typedef struct BlocoCritico{
    int inicio;
    int fim;
    int machine;
    int tam;
} BlocoCritico;

typedef struct Cromossomo{
    int* genes;
    Solution* solucao;
    float chanceR;
    int roletaN[4];
} Cromossomo;

typedef struct Populacao{
    Cromossomo* individuos;
    int numIndividuos;
    Cromossomo* melhorSolucao;
} Populacao;

void iniciarInstancias(const char *filePath, int *numJobs, int *numMachines, Job **jobs, Machine **machines){

    FILE *file = fopen(filePath, "r");

    if(file == NULL) {

        perror("Erro ao abrir as instancias de teste\n");
        
        *jobs = NULL;
        *machines = NULL;
        return;
    }

    if(fscanf(file, "%d %d", numJobs, numMachines) != 2){
        fprintf(stderr, "Erro ao ler o numero de jobs e maquinas do arquivo.\n");
        fclose(file);
        *jobs = NULL;
        *machines = NULL;
        return;
    }

    *jobs = (Job*)malloc(*numJobs * sizeof(Job));
    *machines = (Machine*)malloc(*numMachines * sizeof(Machine));

    for (int i = 0; i < *numMachines; i++){
        (*machines)[i].id = i;
        (*machines)[i].tempoAtual = 0;
        (*machines)[i].numTasks = 0;
        (*machines)[i].tasks = (Task*)malloc(*numJobs * sizeof(Task));
        (*machines)[i].disponivel = 0;
    }

    for (int i = 0; i < *numJobs; i++){
        (*jobs)[i].id = i;
        (*jobs)[i].numTasks = *numMachines;
        (*jobs)[i].operationAtual = 0;
        (*jobs)[i].tasks = (Task*)malloc(*numMachines * sizeof(Task));
        (*jobs)[i].workRemaining = 0;

        for(int j = 0; j < *numMachines; j++){
            (*jobs)[i].tasks[j].operation = j;
            (*jobs)[i].tasks[j].jobId = i;
            (*jobs)[i].tasks[j].startTime = -1;
            (*jobs)[i].tasks[j].endTime = -1;
            (*jobs)[i].tasks[j].sequencia = -1;
            if(fscanf(file, "%d %d", &(*jobs)[i].tasks[j].machine, &(*jobs)[i].tasks[j].duration) != 2) {
                fprintf(stderr, "Erro na leitura das tarefas do Job %d\n", i);
                (*jobs)[i].tasks[j].machine = -1;
                (*jobs)[i].tasks[j].duration = -1;

                *jobs = NULL;
                *machines = NULL;
                return;
            }

            (*jobs)[i].workRemaining += (*jobs)[i].tasks[j].duration;
            
        }
    }


    fclose(file);
}

void printJobs(Job *jobs, int numJobs, int numMachines) {
    
    printf("Numero de Jobs: %d\n", numJobs);
    printf("Numero de Maquinas: %d\n", numMachines);

    for (int i = 0; i < numJobs; i++) {
        printf("Job %d:\n", jobs[i].id);
        printf(" Work restante: %d\n", jobs[i].workRemaining);
        for (int j = 0; j < jobs[i].numTasks; j++) {
            printf("  Task %d: Machine %d, Duration %d, Job ID %d\n", 
                   jobs[i].tasks[j].operation, 
                   jobs[i].tasks[j].machine, 
                   jobs[i].tasks[j].duration, 
                   jobs[i].tasks[j].jobId);
        }
    }
}

void printMachines(Solution* solution){
    
    printf("Numero de Maquinas: %d\n", solution->numMachines);
    printf("Maximo Makespan:  %d\n", solution->maxMakespan);
    printf("Tempo Ocioso Total das Maquinas:  %d\n", solution->totalIdletime);
    printf("Media Tempo de Fluxo dos Jobs:  %.2f\n", solution->mediaFlowtime);

    for (int i = 0; i < solution->numMachines; i++) {
        printf("Machine %d:\n", solution->machines[i].id);
        printf("  tempoAtual: %d\n", solution->machines[i].tempoAtual);
        printf("  Numero de Tarefas: %d\n", solution->machines[i].numTasks);
        for (int j = 0; j < solution->machines[i].numTasks; j++) {
            printf("    Seq %d: Job %d, Task %d: Machine %d, Duration %d, Job ID %d, Start Time %d, End Time %d, Sequencia: %d\n", 
                   j,
                   solution->machines[i].tasks[j].jobId,
                   solution->machines[i].tasks[j].operation, 
                   solution->machines[i].tasks[j].machine, 
                   solution->machines[i].tasks[j].duration, 
                   solution->machines[i].tasks[j].jobId,
                   solution->machines[i].tasks[j].startTime,
                   solution->machines[i].tasks[j].endTime,
                   solution->machines[i].tasks[j].sequencia);
        }
    }
}

void printSolutionToFile(FILE *arquivo, Solution *solution){
    
    fprintf(arquivo, "Numero de Maquinas: %d\n", solution->numMachines);
    fprintf(arquivo, "Maximo Makespan:  %d\n", solution->maxMakespan);
    fprintf(arquivo, "Tempo Ocioso Total das Maquinas:  %d\n", solution->totalIdletime);
    fprintf(arquivo, "Media Tempo de Fluxo dos Jobs:  %.2f\n", solution->mediaFlowtime);

    for(int i = 0; i < solution->numMachines; i++){
        fprintf(arquivo, "Machine %d:\n", solution->machines[i].id);
        fprintf(arquivo, "  tempoAtual: %d\n", solution->machines[i].tempoAtual);
        fprintf(arquivo, "  Numero de Tarefas: %d\n", solution->machines[i].numTasks);
        
        for(int j = 0; j < solution->machines[i].numTasks; j++){
            fprintf(arquivo, "    Task %d: Machine %d, Duration %d, Job ID %d, Start Time %d, End Time %d, Sequencia: %d\n", 
                   solution->machines[i].tasks[j].operation, 
                   solution->machines[i].tasks[j].machine, 
                   solution->machines[i].tasks[j].duration, 
                   solution->machines[i].tasks[j].jobId,
                   solution->machines[i].tasks[j].startTime,
                   solution->machines[i].tasks[j].endTime,
                   solution->machines[i].tasks[j].sequencia);
        }
    }
}

int maquinaCritica(Job *jobs, int numJobs, Machine *machines){
    
    Job *auxJobs = jobs;
    Machine *auxMachines = machines;

    int minStartTime = INT_MAX;
    int minMachineId = INT_MAX;

    for(int i = 0; i < numJobs; i++){
        
        if(auxJobs[i].operationAtual >= auxJobs[i].numTasks) continue;
        
        int machineFreeTime = auxMachines[auxJobs[i].tasks[auxJobs[i].operationAtual].machine].tempoAtual;

        int jobFreeTime = (auxJobs[i].operationAtual > 0)                                    //if(auxJobs[minJobId].operationAtual > 0) 
                           ? auxJobs[i].tasks[auxJobs[i].operationAtual - 1].endTime  //jobFreeTime = auxJobs[minJobId].tasks[auxJobs[minJobId].operationAtual - 1].endTime
                           : 1;                                                                     //else jobFreeTime = 0
                
        int realStartTime = (machineFreeTime > jobFreeTime) ? machineFreeTime : jobFreeTime;

        if(realStartTime < minStartTime){
            minStartTime = realStartTime;
            minMachineId = auxJobs[i].tasks[auxJobs[i].operationAtual].machine;
        }
    }

    return minMachineId;
}

Task* obterPredecessorMaquina(Solution *solution, Task *t){
    
    Machine *maq = &solution->machines[t->machine];
    for (int k = 0; k < maq->numTasks; k++) {
        if(maq->tasks[k].jobId == t->jobId && maq->tasks[k].operation == t->operation) {
            if(k > 0) {
                return &maq->tasks[k - 1];
            }
            return NULL;
        }
    }
    return NULL;
}

Task* caminhoCritico(Solution *solution){
    
    if(solution == NULL || solution->numJobs <= 0 || solution->numMachines <= 0){
        return NULL;
    }

    int numJobs = solution->numJobs;
    int numMachines = solution->numMachines;
    int maxTotalTasks = numJobs * numMachines;

    // 1. Encontrar a tarefa terminal que define o Makespan
    Task *tarefaMakespan = NULL;
    int maxEnd = -1;

    for(int j = 0; j < numJobs; j++){
        // A última operação de cada job está no índice (numMachines - 1)
        Task *tFinal = &solution->jobs[j].tasks[numMachines - 1];
        if(tFinal->endTime > maxEnd){
            maxEnd = tFinal->endTime;
            tarefaMakespan = tFinal;
        }
    }

    if(tarefaMakespan == NULL){
        return NULL;
    }

    // 2. Vetor temporário para reconstruir o caminho de trás para frente
    Task **caminhoReverso = (Task**)malloc(maxTotalTasks * sizeof(Task*));
    int tamCaminho = 0;

    Task *atual = tarefaMakespan;
    caminhoReverso[tamCaminho++] = atual;

    // 3. Retroceder até a primeira tarefa do agendamento (tempo base 1 do spt_twkr)
    while(atual != NULL && atual->startTime > 0){
        Task *predJob = NULL;
        Task *predMaq = NULL;

        // Candidato 1: Predecessor no mesmo Job
        if(atual->operation > 0){
            predJob = &solution->jobs[atual->jobId].tasks[atual->operation - 1];
        }

        // Candidato 2: Predecessor na mesma Máquina
        predMaq = obterPredecessorMaquina(solution, atual);

        // Identifica quem causou o gargalo (quem terminou no instante em que a atual começou)
        // Em caso de empate, ambos são críticos; priorizamos a precedência da máquina ou do job
        if(predMaq != NULL && predMaq->endTime == atual->startTime){
            atual = predMaq;
        }else if(predJob != NULL && predJob->endTime == atual->startTime){
            atual = predJob;
        }else{
            // Chegou ao início da cadeia crítica
            break;
        }

        caminhoReverso[tamCaminho++] = atual;
    }

    // 4. Montar o vetor de retorno na ordem cronológica correta (do início ao fim)
    Task *caminho = (Task*)malloc(tamCaminho * sizeof(Task));
    for(int i = 0; i < tamCaminho; i++){
        caminho[i] = *caminhoReverso[tamCaminho - 1 - i];
    }

    solution->tamCaminhoCritico = tamCaminho;
    solution->caminhoCritico = caminho;

    free(caminhoReverso);
    return caminho;
}

void printCaminhoCritico(Task *caminho, int tamCaminho, int makespan){
    
    if(caminho == NULL || tamCaminho <= 0) {
        printf("Caminho critico vazio ou nao encontrado.\n");
        return;
    }
    printf("\n==================== CAMINHO CRITICO ====================\n");
    printf("Total de tarefas no caminho critico: %d\n", tamCaminho);
    
    int duracaoTotal = 0;
    for (int i = 0; i < tamCaminho; i++) {
        printf("  [%02d] Job %2d | Op %2d | Maq %2d | Dur: %2d | Start: %3d | End: %3d\n",
               i + 1,
               caminho[i].jobId,
               caminho[i].operation,
               caminho[i].machine,
               caminho[i].duration,
               caminho[i].startTime,
               caminho[i].endTime);
        duracaoTotal += caminho[i].duration;
    }
    int dif = makespan - (duracaoTotal);
    printf("Duracao acumulada das tarefas: %d | Makespan: %d\n", duracaoTotal, makespan);
    if(dif == 0) {
        printf("Status: Caminho critico sem folgas (Valido!)\n");
    } else {
        printf("Status: Folga detectada (Diferenca: %d)\n", dif);
    }
    printf("=========================================================\n\n");
}

void printCaminhoCriticoToFile(FILE *arquivo, Task *caminho, int tamCaminho, int makespan){
    
    if(caminho == NULL || tamCaminho <= 0) {
        fprintf(arquivo, "Caminho critico vazio ou nao encontrado.\n");
        return;
    }
    fprintf(arquivo, "\n==================== CAMINHO CRITICO ====================\n");
    fprintf(arquivo, "Total de tarefas no caminho critico: %d\n", tamCaminho);
    
    int duracaoTotal = 0;
    for (int i = 0; i < tamCaminho; i++) {
        fprintf(arquivo, "  [%02d] Job %2d | Op %2d | Maq %2d | Dur: %2d | Start: %3d | End: %3d\n",
                i + 1,
               caminho[i].jobId,
               caminho[i].operation,
               caminho[i].machine,
               caminho[i].duration,
               caminho[i].startTime,
               caminho[i].endTime);
        duracaoTotal += caminho[i].duration;
    }
    int dif = makespan - (duracaoTotal);
    fprintf(arquivo, "Duracao acumulada das tarefas: %d | Makespan: %d\n", duracaoTotal, makespan);
    if(dif == 0) {
        fprintf(arquivo, "Status: Caminho critico sem folgas (Valido!)\n");
    } else {
        fprintf(arquivo, "Status: Folga detectada (Diferenca: %d)\n", dif);
    }
    fprintf(arquivo, "=========================================================\n\n");
}

void printCaminhoCriticoGenes(int *genes, int *mask, int tamGenes){
    
    if(genes == NULL || mask == NULL || tamGenes <= 0){
        printf("(printCaminhoCriticoGenes) Erro no cromossomo ou no tamanho do genes");
        return;
    }

    printf("\nGene: [ ");
    for(int i = 0; i < tamGenes; i++){
        printf("%d ", genes[i]);
    }
    printf("]");

    printf("\nMask: [ ");
    for(int j = 0; j < tamGenes; j++){
        printf("%d ", mask[j]);
    }
    printf("]\n");
}

void calcularScore(Solution *solution){

    int auxMakespan = 0;

    for(int i = 0; i < solution->numMachines; i++){
        if(solution->machines[i].tempoAtual > auxMakespan){
            auxMakespan = solution->machines[i].tempoAtual;
        }
    }

    solution->maxMakespan = auxMakespan;
    
    int sumFlowtime = 0;

    for(int j = 0; j < solution->numJobs; j++){
        sumFlowtime += solution->jobs[j].tasks[solution->numMachines - 1].endTime;
    }

    solution->mediaFlowtime = (float)sumFlowtime/solution->numJobs;


    solution->totalIdletime = 0;
    for(int i = 0; i < solution->numMachines; i++){
        int auxIdletime = solution->machines[i].tempoAtual;
        for(int j = 0; j < solution->machines[i].numTasks; j++){
            auxIdletime -= solution->machines[i].tasks[j].duration;
        }
        solution->totalIdletime += auxIdletime;
    }
}

Task clonarTask(const Task *origem){
    
    Task clone;

    if(origem == NULL){
        memset(&clone, 0, sizeof(Task));
        clone.machine = -1;
        clone.jobId = -1;
        return clone;
    }
    clone.operation  = origem->operation;
    clone.machine    = origem->machine;
    clone.duration   = origem->duration;
    clone.jobId      = origem->jobId;
    clone.startTime  = origem->startTime;
    clone.endTime    = origem->endTime;
    clone.sequencia  = origem->sequencia;
    
    return clone;
}

Job* clonarJob(Job *job){

    if(job == NULL){
        return NULL;
    }

    Job *clone = (Job*)malloc(sizeof(Job));

    if(clone == NULL){
        return NULL;
    }

    clone->id             = job->id;
    clone->numTasks       = job->numTasks;
    clone->operationAtual = job->operationAtual;
    clone->workRemaining  = job->workRemaining;

    if(job->numTasks > 0 && job->tasks != NULL){
        clone->tasks = (Task*)malloc(job->numTasks * sizeof(Task));
        for(int i = 0; i < job->numTasks; i++){
            clone->tasks[i] = clonarTask(&job->tasks[i]);
        }
    }else{
        clone->tasks = NULL;
    }

    return clone;
}

Machine* clonarMachine(Machine *machine){

    if(machine == NULL){
        return NULL;
    }

    Machine *clone = (Machine*)malloc(sizeof(Machine));

    if(clone == NULL){
        return NULL;
    }

    clone->id         = machine->id;
    clone->tempoAtual = machine->tempoAtual;
    clone->numTasks   = machine->numTasks;

    if(machine->numTasks > 0 && machine->tasks != NULL){
        clone->tasks = (Task*)malloc(machine->numTasks * sizeof(Task));
        for(int i = 0; i < machine->numTasks; i++){
            clone->tasks[i] = clonarTask(&machine->tasks[i]);
        }
    }else{
        clone->tasks = NULL;
    }

    return clone;
}

Solution* clonarSolution(Solution *solution){

    if(solution == NULL){
        return NULL;
    }

    Solution *clone = (Solution*)malloc(sizeof(Solution));
    if(clone == NULL){
        return NULL;
    }

    clone->numMachines       = solution->numMachines;
    clone->numJobs           = solution->numJobs;
    clone->numTasks          = solution->numTasks;
    clone->maxMakespan       = solution->maxMakespan;
    clone->mediaFlowtime     = solution->mediaFlowtime;
    clone->totalIdletime     = solution->totalIdletime;
    clone->tamCaminhoCritico = solution->tamCaminhoCritico;
    clone->seed              = solution->seed;

    clone->jobs = (Job*)malloc(clone->numJobs * sizeof(Job));
    for(int i = 0; i < clone->numJobs; i++){
        Job *cloneJob = clonarJob(&solution->jobs[i]);
        clone->jobs[i] = *cloneJob;
        free(cloneJob);
    }

    clone->machines = (Machine*)malloc(clone->numMachines * sizeof(Machine));
    for(int i = 0; i < clone->numMachines; i++){
        Machine *cloneMachine = clonarMachine(&solution->machines[i]);
        clone->machines[i] = *cloneMachine;
        free(cloneMachine);
    }

    if(solution->caminhoCritico != NULL && solution->tamCaminhoCritico > 0){
        clone->caminhoCritico = (Task*)malloc(clone->tamCaminhoCritico * sizeof(Task));
        for(int i = 0; i < clone->tamCaminhoCritico; i++){
            clone->caminhoCritico[i] = clonarTask(&solution->caminhoCritico[i]);
        }
    }else{
        clone->caminhoCritico = NULL;
    }

    return clone;
}

BlocoCritico* clonarBlocoCritico(BlocoCritico *blocos, int numBlocos){

    BlocoCritico *clone = (BlocoCritico*)malloc(numBlocos * sizeof(BlocoCritico));

    for(int i = 0; i < numBlocos; i++){
        clone[i].inicio  = blocos[i].inicio;
        clone[i].fim     = blocos[i].fim;
        clone[i].tam     = blocos[i].tam;
        clone[i].machine = blocos[i].machine;
    }

    return clone;
}

Cromossomo* clonarCromossomo(const Cromossomo *origem, int tamGenes, int copiarSolucao){
    
    if(origem == NULL || origem->genes == NULL || tamGenes <= 0){
        return NULL;
    }
    
    Cromossomo *clone = (Cromossomo*)malloc(sizeof(Cromossomo));
    
    if(clone == NULL) return NULL;
    
    clone->genes = (int*)malloc(tamGenes * sizeof(int));
    
    if(clone->genes == NULL){
        free(clone);
        return NULL;
    }
    
    for(int i = 0; i < tamGenes; i++){
        clone->genes[i] = origem->genes[i];
    }

    clone->chanceR = origem->chanceR;

    for(int i = 0; i < 4; i++){
        clone->roletaN[i] = 1;
    }
    
    clone->solucao = NULL;
    
    if(copiarSolucao && origem->solucao != NULL){
        clone->solucao = clonarSolution(origem->solucao); 
    }
    
    return clone;
}

void liberarSolucao(Solution *sol){
    
    if(sol == NULL) return;
    
    if(sol->jobs != NULL){
        for(int i = 0; i < sol->numJobs; i++){
            if(sol->jobs[i].tasks != NULL){
                free(sol->jobs[i].tasks);
            }
        }
        free(sol->jobs);
    }
    
    if(sol->machines != NULL){
        for(int i = 0; i < sol->numMachines; i++){
            if(sol->machines[i].tasks != NULL){
                free(sol->machines[i].tasks);
            }
        }
        free(sol->machines);
    }
    
    if(sol->caminhoCritico != NULL){
        free(sol->caminhoCritico);
    }
    
    free(sol);
}

void liberarConteudoCromossomo(Cromossomo *cromossomo){
    if(cromossomo == NULL) return;
    
    if(cromossomo->genes != NULL){
        free(cromossomo->genes);
        cromossomo->genes = NULL;
    }
    
    liberarSolucao(cromossomo->solucao);
    cromossomo->solucao = NULL;
}

void liberarCromossomo(Cromossomo *cromossomo){
    if(cromossomo == NULL) return;
    
    // Libera os genes
    if(cromossomo->genes != NULL){
        free(cromossomo->genes);
        cromossomo->genes = NULL;
    }
    
    liberarSolucao(cromossomo->solucao);

    free(cromossomo);
}

void liberarPopulacao(Populacao *populacao){
    
    if(populacao == NULL) return;
    
    // 1. Libera cada individuo da populacao
    if(populacao->individuos != NULL){
        for(int i = 0; i < populacao->numIndividuos; i++){
            liberarConteudoCromossomo(&populacao->individuos[i]);
        }
        free(populacao->individuos);
        populacao->individuos = NULL;
    }

    if(populacao->melhorSolucao != NULL){
        liberarCromossomo(populacao->melhorSolucao);
        populacao->melhorSolucao = NULL;
    }

    // 3. Libera a struct Populacao em si
    free(populacao);
}

Solution* iniciarSolucaoVazia(Job *jobs,int numJobs, int numMachines, int numTasks){

    Solution *solution = (Solution*)malloc(sizeof(Solution));
    solution->numJobs = numJobs;
    solution->numMachines = numMachines;
    solution->numTasks = numTasks;
    solution->maxMakespan = 0;
    solution->mediaFlowtime = 0.0f;
    solution->totalIdletime = 0;
    solution->tamCaminhoCritico = 0;
    solution->caminhoCritico = NULL;
    
    solution->jobs = (Job*)malloc(numJobs * sizeof(Job));
    for(int j = 0; j < numJobs; j++){
        solution->jobs[j].id = j;
        solution->jobs[j].numTasks = numMachines;
        solution->jobs[j].operationAtual = 0;
        solution->jobs[j].workRemaining = jobs[j].workRemaining;
        solution->jobs[j].tasks = (Task*)malloc(numMachines * sizeof(Task));
        for(int op = 0; op < numMachines; op++){
            solution->jobs[j].tasks[op] = clonarTask(&jobs[j].tasks[op]);
        }
    }

    solution->machines = (Machine*)malloc(numMachines * sizeof(Machine));
    for(int m = 0; m < numMachines; m++){
        solution->machines[m].id = m;
        solution->machines[m].tempoAtual = 0;
        solution->machines[m].numTasks = 0;
        solution->machines[m].tasks = (Task*)malloc(numJobs * sizeof(Task));
        solution->machines[m].disponivel = 0;
    }

    return solution;
}

void obterAdjacentesOpMaq(Task *caminhoCritico, int tamCaminho, int idxop, Task **opAnt, Task **opPos){

    *opAnt = NULL;
    *opPos = NULL;

    if(caminhoCritico == NULL || tamCaminho <= 0){
        return;
    }

    if(idxop > 0){
        if(caminhoCritico[idxop - 1].machine == caminhoCritico[idxop].machine){

            *opAnt = &caminhoCritico[idxop - 1];
        }
    }

    if(idxop < tamCaminho - 1){
        if(caminhoCritico[idxop + 1].machine == caminhoCritico[idxop].machine){

            *opPos = &caminhoCritico[idxop + 1];
        }
    }
}

int obterPosicaoNaMaquina(Solution *solution, Task *t) {
    
    if(solution == NULL || t == NULL) return -1;
    
    Machine *maq = &solution->machines[t->machine];
    for (int k = 0; k < maq->numTasks; k++) {
        if(maq->tasks[k].jobId == t->jobId && maq->tasks[k].operation == t->operation) {
            return k;
        }
    }
    return -1;
}

/*
 * Recalculo por Propagacao Seletiva
 * maqId: maquina onde ocorreu a troca
 * posA: indice da primeira tarefa trocada na maquina (posicao k)
 * posB: indice da segunda tarefa trocada na maquina (posicao k+1)
*/
int recalcularSolucaoSeletiva(Solution *solution, int maqId, int posA, int posB){
    
    if(solution == NULL){
        return 0;
    }
    int numJobs = solution->numJobs;
    int numMachines = solution->numMachines;
    int totalTasks = numJobs * numMachines;

    // Estrutura auxiliar de posicao na maquina
    int posNaMaquina[numJobs][numMachines];

    for(int m = 0; m < numMachines; m++){
        for(int k = 0; k < solution->machines[m].numTasks; k++){
            Task *t = &solution->machines[m].tasks[k];
            posNaMaquina[t->jobId][t->operation] = k;
        }
    }
    
    // Fila circular para eventos de propagação
    typedef struct { 
        int jobId; 
        int op; 
    } ParOp;
    // Como uma tarefa nunca é inserida duas vezes simultaneamente (graças à matriz naFila),
    // o tamanho da fila coexistente nunca excede totalTasks.
    int capacidadeFila = totalTasks + 16;
    ParOp *fila = (ParOp*)malloc(capacidadeFila * sizeof(ParOp));
    if(fila == NULL) return 0;
    int inicioFila = 0, fimFila = 0;
    int qtdNaFila = 0;
    
    // Matriz de controle para evitar duplicar o mesmo nó simultaneamente na fila
    int naFila[numJobs][numMachines];
    for(int j = 0; j < numJobs; j++){
        for (int op = 0; op < numMachines; op++) {
            naFila[j][op] = 0;
        }
    }
    
    // Enfileira as tarefas a partir da posição da troca
    Task *t1 = &solution->machines[maqId].tasks[posA];
    Task *t2 = &solution->machines[maqId].tasks[posB];
    
    fila[fimFila] = (ParOp){t1->jobId, t1->operation};
    fimFila = (fimFila + 1) % capacidadeFila;
    qtdNaFila++;
    naFila[t1->jobId][t1->operation] = 1;
    
    fila[fimFila] = (ParOp){t2->jobId, t2->operation};
    fimFila = (fimFila + 1) % capacidadeFila;
    qtdNaFila++;
    naFila[t2->jobId][t2->operation] = 1;
    
    int iteracoes = 0;
    int limiteMaximo = totalTasks * numMachines; // Guarda contra ciclos
    while(qtdNaFila > 0){
        if(++iteracoes > limiteMaximo){
            // Ciclo detectado durante a propagação
            free(fila);
            return 0;
        }
        
        ParOp atual = fila[inicioFila];
        inicioFila = (inicioFila + 1) % capacidadeFila;
        qtdNaFila--;
        int j = atual.jobId;
        int op = atual.op;
        naFila[j][op] = 0;
        
        Task *tJob = &solution->jobs[j].tasks[op];
        int m = tJob->machine;
        int pos = posNaMaquina[j][op];
        
        // 1. Calcula o novo Start Time
        int tempoPredJob = 1;
        if(op > 0){
            tempoPredJob = solution->jobs[j].tasks[op - 1].endTime;
        }
        int tempoPredMaq = 1;
        if(pos > 0){
            tempoPredMaq = solution->machines[m].tasks[pos - 1].endTime;
        }
        
        int novoStart = (tempoPredJob > tempoPredMaq) ? tempoPredJob : tempoPredMaq;
        if(novoStart < 0){
            novoStart = 0;
        }
        
        // Se o horário de início mudou, propaga para os sucessores
        if(novoStart != tJob->startTime){
            tJob->startTime = novoStart;
            tJob->endTime = novoStart + tJob->duration;
            
            // Sincroniza cópia na máquina
            solution->machines[m].tasks[pos].startTime = tJob->startTime;
            solution->machines[m].tasks[pos].endTime = tJob->endTime;
            
            // Enfileira Sucessor no Job
            if(op + 1 < numMachines){
                if(!naFila[j][op + 1]){
                    fila[fimFila] = (ParOp){ j, op + 1 };
                    fimFila = (fimFila + 1) % capacidadeFila;
                    qtdNaFila++;
                    naFila[j][op + 1] = 1;
                }
            }
            
            // Enfileira Sucessor na Máquina
            if(pos + 1 < solution->machines[m].numTasks){
                Task *sucMaq = &solution->machines[m].tasks[pos + 1];
                if(!naFila[sucMaq->jobId][sucMaq->operation]){
                    fila[fimFila] = (ParOp){sucMaq->jobId, sucMaq->operation};
                    fimFila = (fimFila + 1) % capacidadeFila;
                    qtdNaFila++;
                    naFila[sucMaq->jobId][sucMaq->operation] = 1;
                }
            }
        }
    }
    free(fila);
    
    // Atualiza tempoAtual das máquinas
    for(int m = 0; m < numMachines; m++){
        int ultimoIdx = solution->machines[m].numTasks - 1;
        solution->machines[m].tempoAtual = solution->machines[m].tasks[ultimoIdx].endTime;
    }
    
    // Recalcula score e novo caminho crítico
    calcularScore(solution);

    if(solution->caminhoCritico != NULL){
        free(solution->caminhoCritico);
        solution->caminhoCritico = NULL;
    }

    caminhoCritico(solution);

    return 1;
}

Solution* swap(Solution *solution, int pos1, int pos2, int m){

    Task temp = solution->machines[m].tasks[pos1];
    solution->machines[m].tasks[pos1] = solution->machines[m].tasks[pos2];
    solution->machines[m].tasks[pos2] = temp;

    return solution;
}

int obterNumTrocasdeMaquina(Task *caminhoCritico, int tamCaminho){

    int numBlocos = 0;

    for(int i = 0; i < tamCaminho - 1; i++){
        if(caminhoCritico[i].machine == caminhoCritico[i+1].machine){
            numBlocos++;
            while(i < tamCaminho - 1 && caminhoCritico[i].machine == caminhoCritico[i+1].machine){
                i++;
            }
        }
    }

    return numBlocos;
}

int obterNumTrocasdeMaquinaAll(Task *caminhoCritico, int tamCaminho){

    int numBlocos = 0;

    for(int i = 0; i < tamCaminho - 1; i++){
        if(caminhoCritico[i].machine == caminhoCritico[i+1].machine){
            numBlocos++;
            while(i < tamCaminho - 1 && caminhoCritico[i].machine == caminhoCritico[i+1].machine){
                i++;
            }
        }else{
            numBlocos++;
        }
    }

    return numBlocos;
}

BlocoCritico* obterBlocos(Task *caminhoCritico, int tamCaminho, int *numBlocos){

    int numBlocosT = obterNumTrocasdeMaquina(caminhoCritico, tamCaminho);

    if(numBlocosT == 1){
        *numBlocos = INT_MAX;
        return NULL;
    }

    BlocoCritico *blocos = (BlocoCritico*)malloc(numBlocosT * sizeof(BlocoCritico));

    int blocoIdx = 0;
    for(int i = 0; i < tamCaminho - 1; i++){

        if(caminhoCritico[i].machine == caminhoCritico[i+1].machine){
            int inicioBloco = i;
            int maquinaAtual = caminhoCritico[i].machine;
            while(i < tamCaminho - 1 && caminhoCritico[i].machine == caminhoCritico[i+1].machine){
                i++;
            }
            int fimBloco = i;
            int tamBloco = fimBloco - inicioBloco + 1;

            if(tamBloco >= 2){
                blocos[blocoIdx].inicio = inicioBloco;
                blocos[blocoIdx].fim = fimBloco;
                blocos[blocoIdx].machine = maquinaAtual;
                blocos[blocoIdx].tam = tamBloco;
                blocoIdx++;
            }
        }
    }

    if(blocoIdx == 0){
        free(blocos);
        blocos = NULL;

        if(numBlocos != NULL){
            *numBlocos = 0;
        }
    }

    if(numBlocos != NULL){
        *numBlocos = blocoIdx;
    }

    return blocos;
}

BlocoCritico* obterBlocosN67(Task *caminhoCritico, int tamCaminho, int *numBlocos){

    int numBlocosT = obterNumTrocasdeMaquina(caminhoCritico, tamCaminho);

    BlocoCritico *blocos = (BlocoCritico*)malloc(numBlocosT * sizeof(BlocoCritico));

    int blocoIdx = 0;
    for(int i = 0; i < tamCaminho - 1; i++){

        if(caminhoCritico[i].machine == caminhoCritico[i+1].machine){
            int inicioBloco = i;
            int maquinaAtual = caminhoCritico[i].machine;
            while(i < tamCaminho - 1 && caminhoCritico[i].machine == caminhoCritico[i+1].machine){
                i++;
            }
            int fimBloco = i;
            int tamBloco = fimBloco - inicioBloco + 1;

            if(tamBloco >= 3){
                blocos[blocoIdx].inicio = inicioBloco;
                blocos[blocoIdx].fim = fimBloco;
                blocos[blocoIdx].machine = maquinaAtual;
                blocos[blocoIdx].tam = tamBloco;
                blocoIdx++;
            }
        }
    }

    if(blocoIdx == 0){
        free(blocos);
        blocos = NULL;

        if(numBlocos != NULL){
            *numBlocos = 0;
        }
    }

    if(numBlocos != NULL){
        *numBlocos = blocoIdx;
    }

    return blocos;
}

BlocoCritico* obterBlocosAll(Task *caminhoCritico, int tamCaminho, int *numBlocos){

    int numBlocosT = obterNumTrocasdeMaquinaAll(caminhoCritico, tamCaminho);

    if(numBlocosT == 1){
        *numBlocos = INT_MAX;
        return NULL;
    }

    BlocoCritico *blocos = (BlocoCritico*)malloc(tamCaminho * sizeof(BlocoCritico));

    int blocoIdx = 0;
    for(int i = 0; i < tamCaminho; i++){
        if(i < tamCaminho - 1 && caminhoCritico[i].machine == caminhoCritico[i + 1].machine){
            int inicioBloco = i;
            int maquinaAtual = caminhoCritico[i].machine;
            while(i < tamCaminho - 1 && caminhoCritico[i].machine == caminhoCritico[i + 1].machine){
                i++;
            }
            int fimBloco = i;
            int tamBloco = fimBloco - inicioBloco + 1;

            if(tamBloco >= 2){
                blocos[blocoIdx].inicio = inicioBloco;
                blocos[blocoIdx].fim = fimBloco;
                blocos[blocoIdx].machine = maquinaAtual;
                blocos[blocoIdx].tam = tamBloco;
                blocoIdx++;
            }
        }else{
            blocos[blocoIdx].inicio = i;
            blocos[blocoIdx].fim = i;
            blocos[blocoIdx].machine = caminhoCritico[i].machine;
            blocos[blocoIdx].tam = 1;
            blocoIdx++;
        }
    }

    if(blocoIdx == 0){
        free(blocos);
        blocos = NULL;

        if(numBlocos != NULL){
            *numBlocos = 0;
        }
    }

    if(numBlocos != NULL){
        *numBlocos = blocoIdx;
    }

    return blocos;
}

Solution* trocaN5(Solution *solution, ParTask *pares){

    if(solution == NULL || pares == NULL){
        printf("Erro: ponteiros nulos na funcao trocaN5\n");
        return NULL;
    }
    
    if(pares->op1.machine != pares->op2.machine) return NULL;

    int m = pares->op1.machine;
    Solution *auxSolution = clonarSolution(solution);

    int pos1 = obterPosicaoNaMaquina(auxSolution, &pares->op1);
    int pos2 = obterPosicaoNaMaquina(auxSolution, &pares->op2);

    if(pos1 == -1 || pos2 == -1){
        liberarSolucao(auxSolution);
        return NULL;
    }

    int dif = pos1 - pos2;
    if(dif != 1 && dif != -1){
        liberarSolucao(auxSolution);
        return NULL;
    }

    int posA = (pos1 < pos2) ? pos1 : pos2;
    int posB = (pos1 > pos2) ? pos1 : pos2;

    swap(auxSolution, posA, posB, m);

    int viavel = recalcularSolucaoSeletiva(auxSolution, m, posA, posB);

    if(!viavel){
        liberarSolucao(auxSolution);
        return NULL;
    }

    return auxSolution;
    
}

void salvarExecucaoToFile(const char *caminhoSaida, const char *caminhoInstancia, Cromossomo *melhorCromossomo, double tempoExecucao, int numIndividuos, int numGeracoes,
        float chanceDefault, float percCand, float percCandN, float stepN, int movWN, float percCandWN, float percRandInd, float chanceCrossover, float chanceMut, int intensidadeMut,
        float percMutGlobal, int iterMutGlobal, float percClones, int iterResetClones, float percClonesReset, float percTorneioSub, int limiteInferior){
    if(caminhoSaida == NULL || melhorCromossomo == NULL || melhorCromossomo->solucao == NULL){
        printf("(salvarExecucaoToFile) Parametros invalidos para salvar o arquivo.\n");
        return;
    }

    FILE *arquivo = fopen(caminhoSaida, "w");
    if(arquivo == NULL) {
        printf("Erro ao criar o arquivo de saida: %s\n", caminhoSaida);
        return;
    }

    Solution *sol = melhorCromossomo->solucao;
    int tamGenes = sol->numJobs * sol->numMachines;

    fprintf(arquivo, "==================== RESUMO DA EXECUCAO ====================\n");
    if(caminhoInstancia != NULL) {
        fprintf(arquivo, "Instancia: %s\n", caminhoInstancia);
    }
    fprintf(arquivo, "Jobs: %d | Maquinas: %d | Total de Tarefas: %d\n", sol->numJobs, sol->numMachines, tamGenes);
    fprintf(arquivo, "Makespan Final: %d\n", sol->maxMakespan);
    fprintf(arquivo, "Tempo Total de Execucao: %.6f segundos\n\n", tempoExecucao);

    fprintf(arquivo, "==================== PARAMETROS UTILIZADOS =================\n");
    fprintf(arquivo, "numIndividuos: %d\n", numIndividuos);
    fprintf(arquivo, "numGeracoes: %d\n", numGeracoes);
    fprintf(arquivo, "chanceDefault: %.4f\n", chanceDefault);
    fprintf(arquivo, "percCand: %.4f\n", percCand);
    fprintf(arquivo, "percCandN: %.4f\n", percCandN);
    fprintf(arquivo, "stepN: %.4f\n", stepN);
    fprintf(arquivo, "movWN: %d\n", movWN);
    fprintf(arquivo, "percCandWN: %.4f\n", percCandWN);
    fprintf(arquivo, "percRandInd: %.4f\n", percRandInd);
    fprintf(arquivo, "chanceCrossover: %.4f\n", chanceCrossover);
    fprintf(arquivo, "chanceMut: %.4f\n", chanceMut);
    fprintf(arquivo, "intensidadeMut: %d\n", intensidadeMut);
    fprintf(arquivo, "percMutGlobal: %.4f\n", percMutGlobal);
    fprintf(arquivo, "iterMutGlobal: %d\n", iterMutGlobal);
    fprintf(arquivo, "percClones: %.4f\n", percClones);
    fprintf(arquivo, "iterResetClones: %d\n", iterResetClones);
    fprintf(arquivo, "percClonesReset: %.4f\n", percClonesReset);
    fprintf(arquivo, "percTorneioSub: %.4f\n", percTorneioSub);
    fprintf(arquivo, "limiteInferior: %d\n\n", limiteInferior);

    fprintf(arquivo, "==================== MELHOR CROMOSSOMO =====================\n");
    fprintf(arquivo, "chanceR: %.4f\n", melhorCromossomo->chanceR);
    fprintf(arquivo, "Genes (%d): [", tamGenes);
    for (int i = 0; i < tamGenes; i++) {
        fprintf(arquivo, "%d%s", melhorCromossomo->genes[i], (i < tamGenes - 1) ? ", " : "");
    }
    fprintf(arquivo, "]\n\n");

    fprintf(arquivo, "==================== SOLUCAO ===============================\n");
    printSolutionToFile(arquivo, sol);
    fprintf(arquivo, "\n");

    fprintf(arquivo, "==================== CAMINHO CRITICO =======================\n");
    printCaminhoCriticoToFile(arquivo, sol->caminhoCritico, sol->tamCaminhoCritico, sol->maxMakespan);

    fclose(arquivo);
    printf("Resultado salvo com sucesso no arquivo %s!\n", caminhoSaida);
}

Cromossomo* inicializarCromossomoVazio(Job *jobs, int numJobs, Machine *machines, int numMachines){
    
    if(jobs == NULL || machines == NULL || numJobs <= 0 || numMachines <= 0){
        return NULL;
    }

    int tamGenes = numJobs * numMachines;

    Cromossomo *cromossomo = calloc(1, sizeof(Cromossomo));
    cromossomo->genes = calloc(tamGenes, sizeof(int));
    for(int i = 0; i < tamGenes; i++){
        cromossomo->genes[i] = -1;
    }
    cromossomo->solucao = NULL;
    cromossomo->chanceR = -1;
    for(int i = 0; i < 4; i++){
        cromossomo->roletaN[i] = 1;
    }

    return cromossomo;
}

Cromossomo* inicializarCromossomoTopSPTTWKR(Job *jobs, int numJobs, Machine *machines, int numMachines){

    if(jobs == NULL || machines == NULL || numJobs <= 0 || numMachines <= 0){
        return NULL;
    }

    Job *auxJobs = (Job*)malloc(numJobs * sizeof(Job));
    for(int j = 0; j < numJobs; j++){
        auxJobs[j].id = j;
        auxJobs[j].numTasks = numMachines;
        auxJobs[j].operationAtual = 0;
        auxJobs[j].workRemaining = jobs[j].workRemaining;
        auxJobs[j].tasks = (Task*)malloc(numMachines * sizeof(Task));
        for(int op = 0; op < numMachines; op++){
            auxJobs[j].tasks[op] = clonarTask(&jobs[j].tasks[op]);
        }
    }

    Machine *auxMachines = (Machine*)malloc(numMachines * sizeof(Machine));
    for(int m = 0; m < numMachines; m++){
        auxMachines[m].id = m;
        auxMachines[m].tempoAtual = 0;
        auxMachines[m].numTasks = 0;
        auxMachines[m].disponivel = 0;
        auxMachines[m].tasks = (Task*)malloc(numJobs * sizeof(Task)); // <-- ALOCA ESPAÇO PARA AS TAREFAS
    }
    
    int tamGenes = numJobs * numMachines;

    Cromossomo *cromossomo = calloc(1, sizeof(Cromossomo));
    cromossomo->genes = (int*)malloc(tamGenes * sizeof(int));

    int numCandidatos = (numJobs / 2 > 5) ? 5 : numJobs / 2;
    int minMachineId = INT_MIN;  
    int minJobId = INT_MIN;  
    int topJobId[numCandidatos];
    float topIndZ[numCandidatos];

    for(int a = 0; a < numCandidatos; a++){
        topIndZ[a] = FLT_MAX;
        topJobId[a] = INT_MIN;
    }
    

    int i = 0;
    while(i < tamGenes){
        
        minMachineId = maquinaCritica(auxJobs, numJobs, auxMachines);

        for(int j = 0; j < numJobs; j++){
                
            if(auxJobs[j].operationAtual < auxJobs[j].numTasks && auxJobs[j].tasks[auxJobs[j].operationAtual].machine == minMachineId){

                float taskIndZ = (auxJobs[j].workRemaining > 0)
                                 ? (float)auxJobs[j].tasks[auxJobs[j].operationAtual].duration / auxJobs[j].workRemaining
                                 : (float)auxJobs[j].tasks[auxJobs[j].operationAtual].duration / 1.0f;
                for(int k = 0; k < numCandidatos; k++){
                    if(taskIndZ < topIndZ[k]){

                        for(int l = numCandidatos - 1; l > k; l--){
                            topIndZ[l] = topIndZ[l - 1];
                            topJobId[l] = topJobId[l - 1];
                        }
                        topIndZ[k] = taskIndZ;
                        topJobId[k] = auxJobs[j].id;
                        break;
                    }
                }
            }
        }

        int countCandidatos = 0;
        for(int c = 0; c < numCandidatos; c++){
            if(topJobId[c] != INT_MIN){
                countCandidatos++;
            }
        }
        if(countCandidatos == 0){
            printf("Erro: Nenhum candidato encontrado para a maquina %d\n", minMachineId);
            break;
        }

        int randId = rand() % countCandidatos;
        while(topJobId[randId] == INT_MIN){
            randId = rand() % countCandidatos;
        };

        minJobId = topJobId[randId];

        int machineFreeTime = auxMachines[minMachineId].tempoAtual;

        int jobFreeTime = (auxJobs[minJobId].operationAtual > 0)                                    //if(auxJobs[minJobId].operationAtual > 0) 
                           ? auxJobs[minJobId].tasks[auxJobs[minJobId].operationAtual - 1].endTime  //jobFreeTime = auxJobs[minJobId].tasks[auxJobs[minJobId].operationAtual - 1].endTime
                           : 0;                                                                     //else jobFreeTime = 0
                
        int realStartTime = (machineFreeTime > jobFreeTime) ? machineFreeTime : jobFreeTime;

        auxJobs[minJobId].tasks[auxJobs[minJobId].operationAtual].startTime = realStartTime;
        auxJobs[minJobId].tasks[auxJobs[minJobId].operationAtual].endTime = realStartTime + auxJobs[minJobId].tasks[auxJobs[minJobId].operationAtual].duration;
        auxJobs[minJobId].tasks[auxJobs[minJobId].operationAtual].sequencia = i;
        auxJobs[minJobId].workRemaining -= auxJobs[minJobId].tasks[auxJobs[minJobId].operationAtual].duration;

        auxMachines[minMachineId].tasks[auxMachines[minMachineId].numTasks] = auxJobs[minJobId].tasks[auxJobs[minJobId].operationAtual];
        auxMachines[minMachineId].tempoAtual = realStartTime + auxMachines[minMachineId].tasks[auxMachines[minMachineId].numTasks].duration;

        auxMachines[minMachineId].numTasks++;
        auxJobs[minJobId].operationAtual++;

        cromossomo->genes[i] = minJobId;

        i++;

        minMachineId = INT_MIN;
        minJobId = INT_MIN;
        randId = INT_MIN;
        for(int b = 0; b < numCandidatos; b++){
            topIndZ[b] = FLT_MAX;
            topJobId[b] = INT_MIN;
        }
    }

    for(int j = 0; j < numJobs; j++){
        free(auxJobs[j].tasks);
    }
    free(auxJobs);

    for(int m = 0; m < numMachines; m++){
        free(auxMachines[m].tasks);
    }
    free(auxMachines);

    return cromossomo;
}

void fisherYatesShuffle(int *array, int size){

    if(array == NULL || size <= 1) return;

    for (int i = size - 1; i > 0; i--){
        int j = rand() % (i + 1);
        int temp = array[i];
        array[i] = array[j];
        array[j] = temp;
    }
}

Cromossomo* inicializarCromossomoRandom(Job *jobs, int numJobs, Machine *machines, int numMachines){

    if(jobs == NULL || machines == NULL || numJobs <= 0 || numMachines <= 0){
        return NULL;
    }

    int tamGenes = numJobs * numMachines;

    Cromossomo *cromossomo = calloc(1, sizeof(Cromossomo));
    cromossomo->genes = (int*)malloc(tamGenes * sizeof(int));

    for(int i = 0; i < numJobs; i++){
        for(int j = 0; j < numMachines; j++){
            cromossomo->genes[i * numMachines + j] = i;
        }
    }

    fisherYatesShuffle(cromossomo->genes, tamGenes);

    return cromossomo;
}

Solution* decodificacaoGT(Job *jobs, int numJobs, Machine *machines, int numMachines, Cromossomo *cromossomo){

    if(jobs == NULL || machines == NULL || cromossomo == NULL || numJobs <= 0 || numMachines <= 0){
        return NULL;
    }

    int numTasks = numJobs * numMachines;

    Solution *solution = iniciarSolucaoVazia(jobs, numJobs, numMachines, numTasks);

    int opAtual[numJobs];
    int tempoFimJob[numJobs];

    for(int j = 0; j < numJobs; j++){
        opAtual[j] = 0;
        tempoFimJob[j] = 0;
    }
    int tempoFimMaq[numMachines];
    for(int m = 0; m < numMachines; m++){
        tempoFimMaq[m] = 0;
    }
    int geneConsumido[numTasks];
    for(int g = 0; g < numTasks; g++){
        geneConsumido[g] = 0;
    }

    int ponteiroGene = 0;
    int genesReord[numTasks];
    int idxReord = 0;

    for(int scheduled = 0; scheduled < numTasks; scheduled++){
        // Passo A: Identificar o conjunto S e calcular ES e EC de cada operação pronta
        int es[numJobs];
        int ec[numJobs];
        int minEC = INT_MAX;
        int minMachine = -1;

        for(int j = 0; j < numJobs; j++){
            if(opAtual[j] < numMachines){
                int op = opAtual[j];
                int m = jobs[j].tasks[op].machine;
                int dur = jobs[j].tasks[op].duration;
                int startJob = tempoFimJob[j];
                int startMaq = tempoFimMaq[m];
                es[j] = (startJob > startMaq) ? startJob : startMaq;
                ec[j] = es[j] + dur;
                if(ec[j] < minEC){
                    minEC = ec[j];
                    minMachine = m;
                }
            }else{
                es[j] = INT_MAX;
                ec[j] = INT_MAX;
            }
        }

        // Passo B: Formar o conjunto de conflito C na máquina minMachine
        // emC[j] = 1 se a próxima operação do Job j concorre nessa máquina e pode iniciar antes de minEC
        int emC[numJobs];
        for(int j = 0; j < numJobs; j++){
            emC[j] = 0;
            if(opAtual[j] < numMachines){
                int op = opAtual[j];
                if(jobs[j].tasks[op].machine == minMachine &&
                (es[j] < minEC || (es[j] == minEC && ec[j] == minEC))){
                    emC[j] = 1;
                }
            }
        }

        // Passo C: Desempate por Prioridade no Cromossomo
        // Encontra o primeiro gene NÃO consumido que pertença ao conjunto C
        int jobEscolhido = -1;
        int idxGeneEscolhido = -1;

        for(int g = ponteiroGene; g < numTasks; g++){
            if(!geneConsumido[g]){
                int jCandidato = cromossomo->genes[g];
                if(jCandidato >= 0 && jCandidato < numJobs && emC[jCandidato]){
                    jobEscolhido = jCandidato;
                    idxGeneEscolhido = g;
                    break;
                }
            }
        }

        if(idxGeneEscolhido == -1){
            // Cromossomo inválido; retorna NULL para sinalizar falha
            liberarSolucao(solution);
            return NULL;
        }

        // Marca o gene selecionado como consumido
        geneConsumido[idxGeneEscolhido] = 1;
        while(ponteiroGene < numTasks && geneConsumido[ponteiroGene]){
            ponteiroGene++;
        }

        // Acumula o job escolhido na ordem em que GT o agendou
        genesReord[idxReord++] = jobEscolhido;

        // Passo D: Agendar a operação escolhida
        int op = opAtual[jobEscolhido];
        int m = jobs[jobEscolhido].tasks[op].machine;
        int dur = jobs[jobEscolhido].tasks[op].duration;
        int realStart = es[jobEscolhido];
        int realEnd = realStart + dur;

        // Atualiza a Task no Job da Solution
        solution->jobs[jobEscolhido].tasks[op].startTime = realStart;
        solution->jobs[jobEscolhido].tasks[op].endTime = realEnd;
        solution->jobs[jobEscolhido].tasks[op].sequencia = scheduled;

        // Registra a Task na Máquina da Solution
        int idxNaMaq = solution->machines[m].numTasks;
        solution->machines[m].tasks[idxNaMaq] = clonarTask(&solution->jobs[jobEscolhido].tasks[op]);
        solution->machines[m].numTasks++;
        solution->machines[m].tempoAtual = realEnd;

        // Atualiza estados locais
        tempoFimJob[jobEscolhido] = realEnd;
        tempoFimMaq[m] = realEnd;
        opAtual[jobEscolhido]++;
        solution->jobs[jobEscolhido].operationAtual++;
    }

    // Reordena os genes do cromossomo pela sequência real de decodificação GT
    for(int g = 0; g < numTasks; g++){
        cromossomo->genes[g] = genesReord[g];
    }

    // 4. Calcula scores (Makespan, Flowtime, Idletime) e constrói o Caminho Crítico
    calcularScore(solution);
    caminhoCritico(solution);

    // 5. Atualiza o fitness do cromossomo (Makespan minimizado)
    return solution;
}

// Função comparadora para o qsort (ordem crescente de makespan)
int compararCromossomos(const void *a, const void *b){
    const Cromossomo *c1 = (const Cromossomo*)a;
    const Cromossomo *c2 = (const Cromossomo*)b;
    
    // Tratamento de segurança caso algum indivíduo não tenha solução decodificada
    if(c1->solucao == NULL && c2->solucao == NULL) return 0;
    if(c1->solucao == NULL) return 1;   // Indivíduos sem solução vão para o final
    if(c2->solucao == NULL) return -1;
    
    int ms1 = c1->solucao->maxMakespan;
    int ms2 = c2->solucao->maxMakespan;
    
    if(ms1 < ms2) return -1;
    if(ms1 > ms2) return 1;
    return 0;
}

void ordernarCromossomos(Cromossomo *cromossomo, int numCromossomo){
    if(cromossomo == NULL){
        return;
    }

    qsort(cromossomo, numCromossomo, sizeof(Cromossomo), compararCromossomos);
}

// Função para ordenar o vetor de indivíduos da população
void ordenarPopulacao(Populacao *populacao){
    if(populacao == NULL || populacao->individuos == NULL || populacao->numIndividuos <= 1){
        return;
    }
    
    qsort(populacao->individuos, populacao->numIndividuos, sizeof(Cromossomo), compararCromossomos);
}

Populacao* inicializarPopulacao(int numIndividuos, Job *jobs, int numJobs, Machine *machines, int numMachines, float chanceDefault, float percRandInd){

    Populacao* populacao = (Populacao*)malloc(sizeof(Populacao));
    populacao->individuos = (Cromossomo*)malloc(numIndividuos * sizeof(Cromossomo));
    populacao->melhorSolucao = NULL;
    populacao->numIndividuos = numIndividuos;

    int numRandom = numIndividuos * percRandInd;
    int i = 0;

    for(i = 0; i < numRandom; i++){
        Cromossomo *cromossomo = inicializarCromossomoRandom(jobs, numJobs, machines, numMachines);
        populacao->individuos[i] = *cromossomo;
        populacao->individuos[i].chanceR = chanceDefault;
        for(int j = 0; j < 4; j++){
            populacao->individuos[i].roletaN[j] = 1;
        }
        free(cromossomo);
    }
    for(i = numRandom; i < numIndividuos; i++){
        Cromossomo *cromossomo = inicializarCromossomoTopSPTTWKR(jobs, numJobs, machines, numMachines);
        populacao->individuos[i] = *cromossomo;
        populacao->individuos[i].chanceR = chanceDefault;
        for(int j = 0; j < 4; j++){
            populacao->individuos[i].roletaN[j] = 1;
        }
        free(cromossomo);
    }

    return populacao;
}

void resetarRoletaN(Cromossomo *ind){
    if(ind == NULL){
        printf("\n(resetarRoletaN) individuo nulo \n");
        return;
    }

    for(int i = 0; i < 4; i++){
        ind->roletaN[i] = 1;
    }

    return;
}

int verificaCloneTaskMaquina(Task *t1, Task *t2){
    if(t1 == NULL || t2 == NULL){
        printf("\n(verificaCloneTaskMaquina) task nula \n");
        return -1;
    }

    if(t1->jobId != t2->jobId) return 0;
    if(t1->startTime != t2->startTime) return 0;
    if(t1->endTime != t2->endTime) return 0;

    return 1;
}

int verificaCloneSolucao(Solution *s1, Solution *s2){
    if(s1 == NULL || s2 == NULL || s1->numJobs <= 0 || s1->numMachines <= 0 || s1->numTasks <= 0 || s2->numJobs <= 0 || s2->numMachines <= 0 || s2->numTasks <= 0){
        printf("\n(verificaCloneSolucao) solucao nula ou configuracao da solucao invalida\n");
        return -1;
    }

    if(s1->maxMakespan != s2->maxMakespan) return 0;
    if(s1->totalIdletime != s2->totalIdletime) return 0;

    int numTasks = s1->machines[0].numTasks;
    int numMachines = s1->numMachines;

    for(int i = 0; i < numMachines; i++){
        if(s1->machines[i].numTasks != s2->machines[i].numTasks) return 0;
        for(int j = 0; j < numTasks; j++){
            if(!verificaCloneTaskMaquina(&s1->machines[i].tasks[j], &s2->machines[i].tasks[j])) return 0;
        }
    }

    return 1;
}

int verificaCloneCromossomo(Cromossomo *c1, Cromossomo *c2, int tamGenes){
    if(c1 == NULL || c2 == NULL || tamGenes <= 0){
        printf("\n(verificaCloneCromossomo) cromossomo nulo ou tamanho de genes invalido\n");
        return -1;
    }

    if(memcmp(c1->genes, c2->genes, tamGenes * sizeof(int)) != 0) return 0;

    if(!verificaCloneSolucao(c1->solucao, c2->solucao)) return 0;

    return 1;
}

int verificaCloneCromossomoPop(Cromossomo *ind, int tamPopulacao, Cromossomo *cand, int tamGenes){
    if(ind == NULL || cand == NULL || tamGenes <= 0){
        printf("\n(verificaCloneCromossomoPop) individuos/candidato nulo ou inicializacao incorreta\n");
        return -1;
    }

    for(int i = 0; i < tamPopulacao; i++){
        if(verificaCloneCromossomo(&ind[i], cand, tamGenes)) return 0;
    }

    return 1;
}

int verMaxCloneCromossomoPop(Cromossomo *ind, int tamPopulacao, Cromossomo *cand, int tamGenes, int maxClones){
    if(ind == NULL || cand == NULL || tamGenes <= 0 || maxClones < 0){
        printf("\n(verMaxCloneCromossomoPop) Parametros: tamGenes: %d | maxClones: %d", tamGenes, maxClones);
        printf("(verMaxCloneCromossomoPop) Individuos/candidato nulo ou inicializacao incorreta\n");
        return -1;
    }

    int countClone = 0;

    for(int i = 0; i < tamPopulacao; i++){
        if(verificaCloneCromossomo(&ind[i], cand, tamGenes)) countClone++;

        if(countClone > maxClones) return 0;
    }

    return 1;
}

Cromossomo* torneioBinario(Cromossomo *individuos, int tamGenes, int tamPopulacao, int numCandidatos){
    if(individuos == NULL || tamPopulacao <= 0 || numCandidatos <= 0){
        printf("(torneioBinario) individuos nulos ou numero de entrada inválido");
        return NULL;
    }

    Cromossomo *auxInd = calloc(tamPopulacao, sizeof(Cromossomo));
    
    for(int i = 0; i < tamPopulacao; i++){
        Cromossomo *auxC = clonarCromossomo(&individuos[i], tamGenes, 1);
        auxInd[i] = *auxC;
        free(auxC);
    }

    Cromossomo *paisTorneio = calloc(numCandidatos, sizeof(Cromossomo));

    Cromossomo *primeiro = clonarCromossomo(&individuos[0], tamGenes, 1);
    paisTorneio[0] = *primeiro;
    free(primeiro);

    int c = 1;
    while(c < numCandidatos){
        int p1 = rand() % tamPopulacao;
        int p2 = rand() % tamPopulacao;
        if(auxInd[p1].solucao->maxMakespan != -1 && auxInd[p2].solucao->maxMakespan != -1 && p1 != p2){
            if(auxInd[p1].solucao->maxMakespan < auxInd[p2].solucao->maxMakespan){
                Cromossomo *auxC = clonarCromossomo(&auxInd[p1], tamGenes, 1);
                paisTorneio[c] = *auxC;
                c++;
                free(auxC);
                auxInd[p1].solucao->maxMakespan = -1;
            }else{
                Cromossomo *auxC = clonarCromossomo(&auxInd[p2], tamGenes, 1);
                paisTorneio[c] = *auxC;
                c++;
                free(auxC);
                auxInd[p2].solucao->maxMakespan = -1;
            }
        }
    }

    if(auxInd != NULL){
        for(int i = 0; i < tamPopulacao; i++){
            liberarConteudoCromossomo(&auxInd[i]);
        }
        free(auxInd);
    }

    ordernarCromossomos(paisTorneio, numCandidatos);

    return paisTorneio;

}

int distanciaDisjuntiva(Solution *s1, Solution *s2) {
    if(s1 == NULL || s2 == NULL) return INT_MAX;

    int numMachines = s1->numMachines;
    int numJobs = s1->numJobs;
    int dist = 0;

    int posS1[numJobs];
    int posS2[numJobs];

    for (int m = 0; m < numMachines; m++) {
        // Mapeia a posição de cada jobId na máquina m
        for (int k = 0; k < numJobs; k++) {
            posS1[s1->machines[m].tasks[k].jobId] = k;
            posS2[s2->machines[m].tasks[k].jobId] = k;
        }

        // Conta quantos pares (a, b) têm ordem relativa invertida
        for (int a = 0; a < numJobs; a++) {
            for (int b = a + 1; b < numJobs; b++) {
                if((posS1[a] < posS1[b]) != (posS2[a] < posS2[b])) {
                    dist++;
                }
            }
        }
    }

    return dist;
}

int torneioRT(Cromossomo *individuos, Cromossomo *filhos, int tamGenes, int tamPopulacao, int tamFilhos, int distW, int numMaxClones){
    if(individuos == NULL || filhos == NULL || tamPopulacao <= 0 || tamFilhos <= 0 || distW <= 0 || tamGenes <= 0){
        printf("(torneioRT) individuos nulos ou numero de entrada inválido");
        return 0;
    }

    if(tamPopulacao == distW){
        for(int f = 0; f < tamFilhos; f++){
            if(!verMaxCloneCromossomoPop(individuos, tamPopulacao, &filhos[f], tamGenes, numMaxClones)){
                liberarConteudoCromossomo(&filhos[f]);
                continue;
            }

            int idxMS = -1;
            int menorDist = INT_MAX;

            for(int p = 0; p < tamPopulacao; p++){
                if(individuos[p].solucao->maxMakespan >= filhos[f].solucao->maxMakespan){
                    int d = distanciaDisjuntiva(filhos[f].solucao, individuos[p].solucao);
                    if(d < menorDist){
                        menorDist = d;
                        idxMS = p;
                    }
                }
            }

            if(idxMS != -1){
                liberarConteudoCromossomo(&individuos[idxMS]);
                individuos[idxMS] = filhos[f];
            }else{
                liberarConteudoCromossomo(&filhos[f]);
            }
        }
    }else if(tamPopulacao / 2 < distW){
        int limInf = (tamPopulacao / 2) - (distW / 2);
        int limSup = (tamPopulacao / 2) + (distW / 2);
        for(int f = 0; f < tamFilhos; f++){
            if(!verMaxCloneCromossomoPop(individuos, tamPopulacao, &filhos[f], tamGenes, numMaxClones)){
                liberarConteudoCromossomo(&filhos[f]);
                continue;
            }
            int dir = rand() % 2;
            int p1;
            int p2;
            if(!dir){
                p1 = rand() % limInf;
                p2 = p1 + distW;
            }else{
                p1 = limSup - 1 + (rand() % (tamPopulacao - limSup));
                p2 = p1 - distW;
            }

            int idxMS = -1;
            int menorDist = INT_MAX;

            if(p1 < p2){
                for(int p = p1; p <= p2; p++){
                    if(individuos[p].solucao->maxMakespan >= filhos[f].solucao->maxMakespan){
                        int d = distanciaDisjuntiva(filhos[f].solucao, individuos[p].solucao);
                        if(d < menorDist){
                            menorDist = d;
                            idxMS = p;
                        }
                    }
                }
            }else{
                for(int p = p2; p <= p1; p++){
                    if(individuos[p].solucao->maxMakespan >= filhos[f].solucao->maxMakespan){
                        int d = distanciaDisjuntiva(filhos[f].solucao, individuos[p].solucao);
                        if(d < menorDist){
                            menorDist = d;
                            idxMS = p;
                        }
                    }
                }
            }

            if(idxMS != -1){
                liberarConteudoCromossomo(&individuos[idxMS]);
                individuos[idxMS] = filhos[f];
            }else{
                liberarConteudoCromossomo(&filhos[f]);
            }
        }
    }else{
        for(int f = 0; f < tamFilhos; f++){
            if(!verMaxCloneCromossomoPop(individuos, tamPopulacao, &filhos[f], tamGenes, numMaxClones)){
                liberarConteudoCromossomo(&filhos[f]);
                continue;
            }

            int range = tamPopulacao - 2 * distW + 1;
            int p1 = (range > 0) ? (distW - 1) + (rand() % range) : (rand() % tamPopulacao);
            int dir = rand() % 2;
            int p2 = (!dir) ? p1 - distW + 1 : p1 + distW - 1;
            if(p2 < 0) p2 = 0;
            if(p2 >= tamPopulacao) p2 = tamPopulacao - 1;
        
            int idxMS = -1;
            int menorDist = INT_MAX;
            if(p1 < p2){
                for(int p = p1; p <= p2; p++){
                    if(individuos[p].solucao->maxMakespan >= filhos[f].solucao->maxMakespan){
                        int d = distanciaDisjuntiva(filhos[f].solucao, individuos[p].solucao);
                        if(d < menorDist){
                            menorDist = d;
                            idxMS = p;
                        }
                    }
                }
            }else{
                for(int p = p2; p <= p1; p++){
                    if(individuos[p].solucao->maxMakespan >= filhos[f].solucao->maxMakespan){
                        int d = distanciaDisjuntiva(filhos[f].solucao, individuos[p].solucao);
                        if(d < menorDist){
                            menorDist = d;
                            idxMS = p;
                        }
                    }
                }
            }

            if(idxMS != -1){
                liberarConteudoCromossomo(&individuos[idxMS]);
                individuos[idxMS] = filhos[f];
            }else{
                liberarConteudoCromossomo(&filhos[f]);
            }
        }
    }

    return 1;

}

Cromossomo* crossoverPOX(Cromossomo *pai1, Cromossomo *pai2, Job *jobs, int numJobs, Machine *machines, int numMachines){

    if(pai1 == NULL || pai2 == NULL || jobs == NULL || machines == NULL || numJobs <= 0 || numMachines <= 0){
        return NULL;
    }

    int tamGenes = numJobs * numMachines;

    Cromossomo *filho = (Cromossomo*)malloc(sizeof(Cromossomo));
    filho->genes = (int*)malloc(tamGenes * sizeof(int));
    filho->solucao = NULL;
    for(int f = 0; f < tamGenes; f++){
        filho->genes[f] = -1;
    }
    filho->chanceR = (pai1->chanceR + pai2->chanceR) / 2.0f;
    resetarRoletaN(filho);

    int *genesP2 = (int*)malloc(tamGenes * sizeof(int));
    for(int f = 0; f < tamGenes; f++){
        genesP2[f] = pai2->genes[f];
    }

    int *jobset = malloc(numJobs * sizeof(int));
    for(int i = 0; i < numJobs; i++){
        jobset[i] = i;
    }

    int jobsetSize1 = numJobs / 2;
    int *jobset1 = (int*)malloc(jobsetSize1 * sizeof(int));
    
    int jobsetSize2 = numJobs - jobsetSize1;
    int *jobset2 = (int*)malloc(jobsetSize2 * sizeof(int));

    int i = 0;
    int j = 0;
    int k = 0;
    int randJ;
    while(i < jobsetSize1){
        randJ = rand() % numJobs;
        if(jobset[randJ] != -1){
            jobset1[i] = jobset[randJ];
            jobset[randJ] = -1;
            i++;
        }
    }

    for(i = 0, j = 0; i < numJobs; i++){
        if(jobset[i] != -1){
            jobset2[j] = jobset[i];
            j++;
        }
    }

    for(i = 0; i < tamGenes; i++){
        for(j = 0; j < jobsetSize1; j++){
            if(pai1->genes[i] == jobset1[j]){
                filho->genes[i] = pai1->genes[i];
                break;
            }
        }
    }

    for(i = 0; i < tamGenes; i++){
        if(filho->genes[i] == -1){
            int preenchido = 0;
            for(j = 0; j < tamGenes && !preenchido; j++){
                if(genesP2[j] == -1) continue;
                for(k = 0; k < jobsetSize2; k++){
                    if(genesP2[j] == jobset2[k]){
                        filho->genes[i] = genesP2[j];
                        genesP2[j] = -1;
                        preenchido = 1;
                        break;
                    }
                }
            }
        }
    }

    free(genesP2);
    free(jobset);
    free(jobset1);
    free(jobset2);

    return filho;
}

Cromossomo* crossoverLOX(Cromossomo *pai1, Cromossomo *pai2, Job *jobs, int numJobs, Machine *machines, int numMachines){
    
    if(pai1 == NULL || pai2 == NULL || jobs == NULL || machines == NULL || numJobs <= 0 || numMachines <= 0){
        return NULL;
    }

    int tamGenes = numJobs * numMachines;

    Cromossomo *filho = (Cromossomo*)malloc(sizeof(Cromossomo));
    filho->genes = (int*)malloc(tamGenes * sizeof(int));
    filho->solucao = NULL;
    for(int f = 0; f < tamGenes; f++){
        filho->genes[f] = -1;
    }
    filho->chanceR = (pai1->chanceR + pai2->chanceR) / 2.0f;
    resetarRoletaN(filho);

    int *genesP2 = (int*)malloc(tamGenes * sizeof(int));
    for(int f = 0; f < tamGenes; f++){
        genesP2[f] = pai2->genes[f];
    }

    int maxPc1 = (tamGenes / 2) - 1;
    int pc1 = (maxPc1 > 0) ? (rand() % maxPc1) : 0;

    double perc2 = (40 + rand() % 21) / 100.0;
    int offset = (int)(tamGenes * perc2);
    int pc2 = (pc1 + offset >= tamGenes) ? (tamGenes - 1) : (pc1 + offset);

    for(int i = pc1; i <= pc2; i++){
        filho->genes[i] = pai1->genes[i];
        for(int j = 0; j < tamGenes; j++){
            if(genesP2[j] == pai1->genes[i]){
                genesP2[j] = -1;
                break;
            }
        }
    }

    for(int i = 0; i < tamGenes; i++){
        if(filho->genes[i] == -1){
            for(int j = 0; j < tamGenes; j++){
                if(genesP2[j] != -1){
                    filho->genes[i] = genesP2[j];
                    genesP2[j] = -1;
                    break;
                }
            }
        }
    }

    free(genesP2);
    free(filho->solucao);
    return filho;
}

// Retorna 1 se o movimento é promissor (LB < melhorMakespan),
// ou 0 se deve ser podado (LB >= melhorMakespan).
// Premissa: válido quando as tarefas envolvidas são críticas (tail = maxMakespan - endTime).
int podaLimiteInferiorInsert(Solution *sol, int posSrc, int posDest, int m, int melhorMakespan) {
    if(posSrc == posDest) return 0;

    Machine *maq = &sol->machines[m];
    int makespanAtual = sol->maxMakespan;

    #define TAIL_CRIT(t) (makespanAtual - (t)->endTime)
    #define END_JP(t) (((t)->operation > 0) ? sol->jobs[(t)->jobId].tasks[(t)->operation - 1].endTime : 0)
    #define TAIL_JS(t) (((t)->operation + 1 < sol->jobs[(t)->jobId].numTasks) \
        ? (sol->jobs[(t)->jobId].tasks[(t)->operation + 1].duration + \
           (makespanAtual - sol->jobs[(t)->jobId].tasks[(t)->operation + 1].endTime)) \
        : 0)

    int lb = 0;

    if(posSrc < posDest) {
        // Movimento para frente: tSrc vai para depois de tDest
        int k = posDest - posSrc;
        int newEnd[k + 1];

        int prevEndM = (posSrc > 0) ? maq->tasks[posSrc - 1].endTime : 0;
        for (int i = 0; i < k; i++) {
            Task *w = &maq->tasks[posSrc + 1 + i];
            int endJP = END_JP(w);
            int r = (prevEndM > endJP) ? prevEndM : endJP;
            newEnd[i] = r + w->duration;
            prevEndM = newEnd[i];
        }

        Task *tSrc = &maq->tasks[posSrc];
        int endJP_src = END_JP(tSrc);
        int rSrc = (prevEndM > endJP_src) ? prevEndM : endJP_src;
        newEnd[k] = rSrc + tSrc->duration;

        int nextTailM = 0;
        if(posDest + 1 < maq->numTasks) {
            Task *succM = &maq->tasks[posDest + 1];
            nextTailM = succM->duration + TAIL_CRIT(succM);
        }

        int qJS_src = TAIL_JS(tSrc);
        int qSrc = (nextTailM > qJS_src) ? nextTailM : qJS_src;
        if(newEnd[k] + qSrc > lb) lb = newEnd[k] + qSrc;
        if(lb >= melhorMakespan) return 0;

        nextTailM = tSrc->duration + qSrc;
        for (int i = k - 1; i >= 0; i--) {
            Task *w = &maq->tasks[posSrc + 1 + i];
            int qJS = TAIL_JS(w);
            int q = (nextTailM > qJS) ? nextTailM : qJS;
            if(newEnd[i] + q > lb) lb = newEnd[i] + q;
            if(lb >= melhorMakespan) return 0;
            nextTailM = w->duration + q;
        }
    } else {
        // Movimento para trás: tSrc vai para antes de tDest
        int k = posSrc - posDest;
        int newEnd[k + 1];

        Task *tSrc = &maq->tasks[posSrc];
        int prevEndM = (posDest > 0) ? maq->tasks[posDest - 1].endTime : 0;
        int endJP_src = END_JP(tSrc);
        int rSrc = (prevEndM > endJP_src) ? prevEndM : endJP_src;
        newEnd[0] = rSrc + tSrc->duration;
        prevEndM = newEnd[0];

        for (int i = 0; i < k; i++) {
            Task *w = &maq->tasks[posDest + i];
            int endJP = END_JP(w);
            int r = (prevEndM > endJP) ? prevEndM : endJP;
            newEnd[i + 1] = r + w->duration;
            prevEndM = newEnd[i + 1];
        }

        int nextTailM = 0;
        if(posSrc + 1 < maq->numTasks) {
            Task *succM = &maq->tasks[posSrc + 1];
            nextTailM = succM->duration + TAIL_CRIT(succM);
        }

        for (int i = k - 1; i >= 0; i--) {
            Task *w = &maq->tasks[posDest + i];
            int qJS = TAIL_JS(w);
            int q = (nextTailM > qJS) ? nextTailM : qJS;
            if(newEnd[i + 1] + q > lb) lb = newEnd[i + 1] + q;
            if(lb >= melhorMakespan) return 0;
            nextTailM = w->duration + q;
        }

        int qJS_src = TAIL_JS(tSrc);
        int qSrc = (nextTailM > qJS_src) ? nextTailM : qJS_src;
        if(newEnd[0] + qSrc > lb) lb = newEnd[0] + qSrc;
        if(lb >= melhorMakespan) return 0;
    }

    #undef TAIL_CRIT
    #undef END_JP
    #undef TAIL_JS

    return 1;
}

int calcularLimiteInferior(Job *jobs, int numJobs, int numMachines) {
    if(jobs == NULL || numJobs <= 0 || numMachines <= 0) {
        return 0;
    }

    int *cargaMaquinas = (int*)calloc(numMachines, sizeof(int));
    if(cargaMaquinas == NULL) {
        return 0;
    }

    int maxJob = 0;
    for (int i = 0; i < numJobs; i++) {
        int somaJob = 0;
        for (int j = 0; j < jobs[i].numTasks; j++) {
            int dur = jobs[i].tasks[j].duration;
            int maq = jobs[i].tasks[j].machine;
            somaJob += dur;
            if(maq >= 0 && maq < numMachines) {
                cargaMaquinas[maq] += dur;
            }
        }
        if(somaJob > maxJob) {
            maxJob = somaJob;
        }
    }

    int maxMaq = 0;
    for (int m = 0; m < numMachines; m++) {
        if(cargaMaquinas[m] > maxMaq) {
            maxMaq = cargaMaquinas[m];
        }
    }

    free(cargaMaquinas);
    return (maxJob > maxMaq) ? maxJob : maxMaq;
}

int recalcularSolucaoInsert(Cromossomo *cromossomo, int tamGenes){
    if(cromossomo == NULL || cromossomo->solucao == NULL || cromossomo->genes == NULL){
        return 0;
    }

    Solution *solution = cromossomo->solucao;
    int numJobs = solution->numJobs;
    int numMachines = solution->numMachines;
    int totalTasks = numJobs * numMachines;

    if(tamGenes != totalTasks){
        return 0;
    }

    // 1. Mapear posição de cada (jobId, operation) dentro da respectiva máquina
    int posNaMaquina[numJobs][numMachines];
    for(int m = 0; m < numMachines; m++){
        for(int k = 0; k < solution->machines[m].numTasks; k++){
            Task *t = &solution->machines[m].tasks[k];
            posNaMaquina[t->jobId][t->operation] = k;
        }
    }

    // 2. Calcular grau de entrada (0, 1 ou 2) de cada operação
    int grauEntrada[numJobs][numMachines];
    for(int j = 0; j < numJobs; j++){
        for(int op = 0; op < numMachines; op++){
            int grau = 0;
            if(op > 0) grau++;                       // predecessor no job
            if(posNaMaquina[j][op] > 0) grau++;      // predecessor na máquina
            grauEntrada[j][op] = grau;
        }
    }

    typedef struct {
        int jobId;
        int op;
        int readyStart; // usado para desempatar em ordem cronológica
    } NodePronto;

    NodePronto *prontos = (NodePronto*)malloc(totalTasks * sizeof(NodePronto));
    int *genesTemp = (int*)malloc(totalTasks * sizeof(int));
    if(prontos == NULL || genesTemp == NULL){
        free(prontos);
        free(genesTemp);
        return 0;
    }

    int qtdProntos = 0;

    // 3. Inserir todas as tarefas iniciais (grauEntrada == 0)
    for(int j = 0; j < numJobs; j++){
        for(int op = 0; op < numMachines; op++){
            if(grauEntrada[j][op] == 0){
                prontos[qtdProntos++] = (NodePronto){j, op, 0};
            }
        }
    }

    // 4. Loop de Kahn (escolhendo o pronto de menor readyStart para manter genes cronológico)
    int count = 0;
    while(qtdProntos > 0){
        int melhorIdx = 0;
        for(int i = 1; i < qtdProntos; i++){
            if(prontos[i].readyStart < prontos[melhorIdx].readyStart){
                melhorIdx = i;
            }
        }

        NodePronto atual = prontos[melhorIdx];
        prontos[melhorIdx] = prontos[--qtdProntos];

        int j = atual.jobId;
        int op = atual.op;
        Task *tJob = &solution->jobs[j].tasks[op];
        int m = tJob->machine;
        int pos = posNaMaquina[j][op];

        int tempoPredJob = (op > 0) ? solution->jobs[j].tasks[op - 1].endTime : 0;
        int tempoPredMaq = (pos > 0) ? solution->machines[m].tasks[pos - 1].endTime : 0;
        int novoStart = (tempoPredJob > tempoPredMaq) ? tempoPredJob : tempoPredMaq;
        if(novoStart < 0) novoStart = 0;
        int novoEnd = novoStart + tJob->duration;

        // Atualiza Task no Job e na Máquina
        tJob->startTime = novoStart;
        tJob->endTime = novoEnd;
        tJob->sequencia = count;

        solution->machines[m].tasks[pos].startTime = novoStart;
        solution->machines[m].tasks[pos].endTime = novoEnd;
        solution->machines[m].tasks[pos].sequencia = count;

        genesTemp[count] = j;
        count++;

        // Libera sucessor no Job
        if(op + 1 < numMachines){
            grauEntrada[j][op + 1]--;
            if(grauEntrada[j][op + 1] == 0){
                int posSuc = posNaMaquina[j][op + 1];
                int mSuc = solution->jobs[j].tasks[op + 1].machine;
                int endMaq = (posSuc > 0) ? solution->machines[mSuc].tasks[posSuc - 1].endTime : 0;
                int rs = (novoEnd > endMaq) ? novoEnd : endMaq;
                prontos[qtdProntos++] = (NodePronto){j, op + 1, rs};
            }
        }

        // Libera sucessor na Máquina
        if(pos + 1 < solution->machines[m].numTasks){
            Task *sucMaq = &solution->machines[m].tasks[pos + 1];
            int jSuc = sucMaq->jobId;
            int opSuc = sucMaq->operation;
            grauEntrada[jSuc][opSuc]--;
            if(grauEntrada[jSuc][opSuc] == 0){
                int endJob = (opSuc > 0) ? solution->jobs[jSuc].tasks[opSuc - 1].endTime : 0;
                int rs = (novoEnd > endJob) ? novoEnd : endJob;
                prontos[qtdProntos++] = (NodePronto){jSuc, opSuc, rs};
            }
        }
    }

    free(prontos);

    // 5. Se não processou todas as tarefas, existe ciclo -> solução inviável
    if(count != totalTasks){
        free(genesTemp);
        return 0;
    }

    // 6. Atualiza genes do cromossomo conforme a ordem do recálculo
    for(int g = 0; g < totalTasks; g++){
        cromossomo->genes[g] = genesTemp[g];
    }
    free(genesTemp);

    // 7. Atualiza tempoAtual das máquinas, score e caminho crítico
    for(int m = 0; m < numMachines; m++){
        int ultimoIdx = solution->machines[m].numTasks - 1;
        solution->machines[m].tempoAtual = solution->machines[m].tasks[ultimoIdx].endTime;
    }

    calcularScore(solution);

    if(solution->caminhoCritico != NULL){
        free(solution->caminhoCritico);
        solution->caminhoCritico = NULL;
    }
    caminhoCritico(solution);

    return 1;
}

int* caminhoCriticoGenes(Cromossomo *ind, int tamGenes){
    
    if(ind == NULL || tamGenes <= 0){
        printf("(caminhoCriticoGenes) Erro no cromossomo ou no tamanho do genes");
        return NULL;
    }

    int *maskGenes = (int*)malloc(tamGenes * sizeof(int));
    for(int i = 0; i < tamGenes; i++){
        maskGenes[i] = 0;
    }
    for(int j = 0; j < ind->solucao->tamCaminhoCritico; j++){
        maskGenes[ind->solucao->caminhoCritico[j].sequencia] = 1;
    }

    return maskGenes;
}

int clipN5(Solution *solution, BlocoCritico bloco, int posSrc, int posDest, int m){
    if(solution == NULL || solution->caminhoCritico == NULL || solution->tamCaminhoCritico <= 0){
        return 0;
    }

    if(bloco.tam < 2 || m != bloco.machine){
        return 0;
    }

    int dif = posSrc - posDest;
    if(dif != 1 && dif != -1){
        return 0;
    }

    int posU = obterPosicaoNaMaquina(solution, &solution->caminhoCritico[bloco.inicio]);
    int posV = obterPosicaoNaMaquina(solution, &solution->caminhoCritico[bloco.fim]);
    if(posU < 0 || posV < 0){
        return 0;
    }

    int posA = (posSrc < posDest) ? posSrc : posDest;
    int posB = posA + 1;

    if(posA < posU || posB > posV){
        return 0;
    }

    if(posA != posU && posB != posV){
        return 0;
    }

    if(bloco.inicio == 0 && posA == posU){
        return 0;
    }

    if(bloco.fim == solution->tamCaminhoCritico - 1 && posB == posV){
        return 0;
    }

    return 1;
}

int clipN6(Solution *solution, BlocoCritico bloco, int posSrc, int posDest, int m){
    Task *tSrc = &solution->machines[m].tasks[posSrc];
    Task *tDest = &solution->machines[m].tasks[posDest];
    if(bloco.inicio == 0 && posDest == obterPosicaoNaMaquina(solution, &solution->caminhoCritico[bloco.fim])) return 0;
    if(bloco.fim == solution->tamCaminhoCritico - 1 && posDest == obterPosicaoNaMaquina(solution, &solution->caminhoCritico[bloco.inicio])) return 0;
    if(posSrc == posDest) return 0;

    if(posSrc < posDest && tSrc->operation + 1 < solution->jobs[tSrc->jobId].numTasks){
        if(solution->jobs[tDest->jobId].tasks[tDest->operation].endTime > solution->jobs[tSrc->jobId].tasks[tSrc->operation + 1].startTime) return 0;
    }
    if(posSrc > posDest && tSrc->operation > 0){
        if(solution->jobs[tDest->jobId].tasks[tDest->operation].startTime < solution->jobs[tSrc->jobId].tasks[tSrc->operation - 1].endTime) return 0;
    }
    
    return 1;
}

int clipN7(Solution *solution, BlocoCritico bloco, int posSrc, int posDest, int m){
    Task *tSrc = &solution->machines[m].tasks[posSrc];
    Task *tDest = &solution->machines[m].tasks[posDest];
    if(bloco.inicio == 0 && posSrc == obterPosicaoNaMaquina(solution, &solution->caminhoCritico[bloco.fim])) return 0;
    if(bloco.fim == solution->tamCaminhoCritico - 1 && posSrc == obterPosicaoNaMaquina(solution, &solution->caminhoCritico[bloco.inicio])) return 0;
    if(posSrc == posDest) return 0;

    if(posSrc < posDest && tSrc->operation + 1 < solution->jobs[tSrc->jobId].numTasks){
        if(solution->jobs[tDest->jobId].tasks[tDest->operation].endTime > solution->jobs[tSrc->jobId].tasks[tSrc->operation + 1].startTime) return 0;
    }
    if(posSrc > posDest && tSrc->operation > 0){
        if(solution->jobs[tDest->jobId].tasks[tDest->operation].startTime < solution->jobs[tSrc->jobId].tasks[tSrc->operation - 1].endTime) return 0;
    }
    
    return 1;
}

int clipEN8(Solution *solution, BlocoCritico bloco, int posSrc, int posDest, int m){
    if(posSrc == posDest) return 0;

    int posU = obterPosicaoNaMaquina(solution, &solution->caminhoCritico[bloco.inicio]);
    int posV = obterPosicaoNaMaquina(solution, &solution->caminhoCritico[bloco.fim]);
    if(posU < 0 || posV < 0) return 0;

    if(posDest >= posU && posDest <= posV) return 0;

    Task *tSrc  = &solution->machines[m].tasks[posSrc];
    Task *tDest = &solution->machines[m].tasks[posDest];
    Task *tU    = &solution->machines[m].tasks[posU];
    Task *tV    = &solution->machines[m].tasks[posV];

    if(bloco.inicio == 0 && posDest < posU) return 0;

    if(bloco.inicio == 0 && posSrc == 0) return 0;

    if(bloco.fim == solution->tamCaminhoCritico - 1 && posDest > posV) return 0;

    if(bloco.fim == solution->tamCaminhoCritico - 1 && posSrc == posV) return 0;

    if(posSrc < posDest){
        if(tDest->endTime >= tV->endTime) return 0;

        if(tSrc->operation + 1 < solution->jobs[tSrc->jobId].numTasks){
            int startJS = solution->jobs[tSrc->jobId].tasks[tSrc->operation + 1].startTime;
            if(tDest->endTime > startJS) return 0;
        }
    }else{
        int endJP = (tSrc->operation > 0)
            ? solution->jobs[tSrc->jobId].tasks[tSrc->operation - 1].endTime
            : 0;

        int maxInicio = (tDest->startTime > endJP) ? tDest->startTime : endJP;
        if(maxInicio + tSrc->duration >= tU->startTime) return 0;

        if(tSrc->operation > 0 && tDest->startTime < endJP) return 0;
    }

    return 1;
}

Solution* insert(Solution *solution, int posSrc, int posDest, int m){

    int dist = posSrc - posDest;

    if(dist == 0) return solution;
    else if(dist > 0){
        Task temp = solution->machines[m].tasks[posSrc];
        for(int pos = posSrc; pos > posDest; pos--){
            solution->machines[m].tasks[pos] = solution->machines[m].tasks[pos - 1];
        }
        solution->machines[m].tasks[posDest] = temp;
    }else{
        Task temp = solution->machines[m].tasks[posSrc];
        for(int pos = posSrc; pos < posDest; pos++){
            solution->machines[m].tasks[pos] = solution->machines[m].tasks[pos + 1];
        }
        solution->machines[m].tasks[posDest] = temp;
    }

    return solution;
}

Cromossomo* BILS_EN8(Cromossomo *ind, int tamGenes, float percCand){
    if(ind == NULL || tamGenes <= 0 || percCand <= 0.0f || percCand > 1.0f){
        printf("(BILS_EN8) Erro no cromossomo ou no tamanho do genes\n");
        return NULL;
    }

    int numBlocos = 0;
    BlocoCritico *blocos = obterBlocosAll(ind->solucao->caminhoCritico, ind->solucao->tamCaminhoCritico, &numBlocos);

    if(blocos == NULL && numBlocos == INT_MAX){
        //printf("(BILS_EN8) Limite inferior atingido para a vizinhanca EN8\n");
        return NULL;
    }else if(blocos == NULL || numBlocos <= 0){
        printf("(BILS_EN8) Blocos nulos ou numero de blocos igual a 0!\n");
        return ind;
    }

    int maxElegiveis = ind->solucao->tamCaminhoCritico - 2;
    if(maxElegiveis <= 0){
        free(blocos);
        return ind;
    }

    int numCand = (ind->solucao->tamCaminhoCritico * percCand < 1) ? 1 : (int)(ind->solucao->tamCaminhoCritico * percCand);
    if(numCand > maxElegiveis) numCand = maxElegiveis;

    Cromossomo *auxCr = NULL;
    Cromossomo *melhorCr = NULL;
    int melhorMakespan = ind->solucao->maxMakespan;
    
    Task *caminhoCritico = calloc(ind->solucao->tamCaminhoCritico, sizeof(Task));
    for(int i = 0; i < ind->solucao->tamCaminhoCritico; i++){
        caminhoCritico[i] = clonarTask(&ind->solucao->caminhoCritico[i]);
    }

    int c = 0;
    int tentativas = 0;
    int maxTentativas = numCand * 10;
    while(c < numCand && tentativas < maxTentativas){
        tentativas++;
        int randBloco = rand() % numBlocos;
        int randBlocoOpSrc = blocos[randBloco].inicio + rand() % (blocos[randBloco].fim - blocos[randBloco].inicio + 1);
        if(randBlocoOpSrc != 0 && randBlocoOpSrc != ind->solucao->tamCaminhoCritico - 1 && caminhoCritico[randBlocoOpSrc].jobId != -1){
            int popIni = obterPosicaoNaMaquina(ind->solucao, &ind->solucao->caminhoCritico[blocos[randBloco].inicio]);
            int popFim = obterPosicaoNaMaquina(ind->solucao, &ind->solucao->caminhoCritico[blocos[randBloco].fim]);
            int popSrc = obterPosicaoNaMaquina(ind->solucao, &ind->solucao->caminhoCritico[randBlocoOpSrc]);
            if(popIni < 0 || popFim < 0 || popSrc < 0){
                continue;
            }
            for(int popDest = 0; popDest < popIni; popDest++){
                if(clipEN8(ind->solucao, blocos[randBloco], popSrc, popDest, blocos[randBloco].machine)){
                    auxCr = clonarCromossomo(ind, tamGenes, 1);

                    auxCr->solucao = insert(auxCr->solucao, popSrc, popDest, blocos[randBloco].machine);

                    int viavel = recalcularSolucaoInsert(auxCr, tamGenes);

                    if(!viavel){
                        liberarCromossomo(auxCr);
                        auxCr = NULL;
                        continue;
                    }

                    if(melhorMakespan > auxCr->solucao->maxMakespan){
                        if(melhorCr != NULL) liberarCromossomo(melhorCr);
                        melhorCr = auxCr;
                        melhorMakespan = melhorCr->solucao->maxMakespan;
                    }else{
                        liberarCromossomo(auxCr);
                    }
                    auxCr = NULL;
                }
            }

            for(int popDest = popFim + 1; popDest < ind->solucao->machines[blocos[randBloco].machine].numTasks; popDest++){
                if(clipEN8(ind->solucao, blocos[randBloco], popSrc, popDest, blocos[randBloco].machine)){
                    auxCr = clonarCromossomo(ind, tamGenes, 1);

                    auxCr->solucao = insert(auxCr->solucao, popSrc, popDest, blocos[randBloco].machine);

                    int viavel = recalcularSolucaoInsert(auxCr, tamGenes);

                    if(!viavel){
                        liberarCromossomo(auxCr);
                        auxCr = NULL;
                        continue;
                    }

                    if(melhorMakespan > auxCr->solucao->maxMakespan){
                        if(melhorCr != NULL) liberarCromossomo(melhorCr);
                        melhorCr = auxCr;
                        melhorMakespan = melhorCr->solucao->maxMakespan;
                    }else{
                        liberarCromossomo(auxCr);
                    }
                    auxCr = NULL;
                }
            }
            tentativas = 0;
            caminhoCritico[randBlocoOpSrc].jobId = -1;
            c++;
        }
    }

    if(caminhoCritico != NULL){
        free(caminhoCritico);
    }
    if(blocos != NULL){
        free(blocos);
    }

    return (melhorCr != NULL) ? melhorCr : ind;
}

Cromossomo* WILS_EN8(Cromossomo *ind, int tamGenes, float percCand){
    if(ind == NULL || tamGenes <= 0 || percCand <= 0.0f || percCand > 1.0f){
        printf("(WILS_EN8) Erro no cromossomo ou no tamanho do genes\n");
        return NULL;
    }

    int numBlocos = 0;
    BlocoCritico *blocos = obterBlocosAll(ind->solucao->caminhoCritico, ind->solucao->tamCaminhoCritico, &numBlocos);

    if(blocos == NULL && numBlocos == INT_MAX){
        //printf("(WILS_EN8) Limite inferior atingido para a vizinhanca EN8\n");
        return NULL;
    }else if(blocos == NULL || numBlocos <= 0){
        printf("(WILS_EN8) Blocos nulos ou numero de blocos igual a 0!\n");
        return ind;
    }
    
    int maxElegiveis = ind->solucao->tamCaminhoCritico - 2;
    if(maxElegiveis <= 0){
        free(blocos);
        return ind;
    }

    int numCand = (ind->solucao->tamCaminhoCritico * percCand < 1) ? 1 : (int)(ind->solucao->tamCaminhoCritico * percCand);
    if(numCand > maxElegiveis) numCand = maxElegiveis;

    Cromossomo *auxCr = NULL;
    Cromossomo *piorCr = NULL;
    int piorMakespan = INT_MIN;
    
    Task *caminhoCritico = calloc(ind->solucao->tamCaminhoCritico, sizeof(Task));
    for(int i = 0; i < ind->solucao->tamCaminhoCritico; i++){
        caminhoCritico[i] = clonarTask(&ind->solucao->caminhoCritico[i]);
    }

    int c = 0;
    int tentativas = 0;
    int maxTentativas = numCand * 10;
    while(c < numCand && tentativas < maxTentativas){
        tentativas++;
        int randBloco = rand() % numBlocos;
        int randBlocoOpSrc = blocos[randBloco].inicio + rand() % (blocos[randBloco].fim - blocos[randBloco].inicio + 1);
        if(randBlocoOpSrc != 0 && randBlocoOpSrc != ind->solucao->tamCaminhoCritico - 1 && caminhoCritico[randBlocoOpSrc].jobId != -1){
            int popIni = obterPosicaoNaMaquina(ind->solucao, &ind->solucao->caminhoCritico[blocos[randBloco].inicio]);
            int popFim = obterPosicaoNaMaquina(ind->solucao, &ind->solucao->caminhoCritico[blocos[randBloco].fim]);
            int popSrc = obterPosicaoNaMaquina(ind->solucao, &ind->solucao->caminhoCritico[randBlocoOpSrc]);
            if(popIni < 0 || popFim < 0 || popSrc < 0){
                continue;
            }
            for(int popDest = 0; popDest < popIni; popDest++){
                if(clipEN8(ind->solucao, blocos[randBloco], popSrc, popDest, blocos[randBloco].machine)){
                    auxCr = clonarCromossomo(ind, tamGenes, 1);

                    auxCr->solucao = insert(auxCr->solucao, popSrc, popDest, blocos[randBloco].machine);

                    int viavel = recalcularSolucaoInsert(auxCr, tamGenes);

                    if(!viavel){
                        liberarCromossomo(auxCr);
                        auxCr = NULL;
                        continue;
                    }

                    if(piorMakespan < auxCr->solucao->maxMakespan){
                        if(piorCr != NULL) liberarCromossomo(piorCr);
                        piorCr = auxCr;
                        piorMakespan = piorCr->solucao->maxMakespan;
                    }else{
                        liberarCromossomo(auxCr);
                    }
                    auxCr = NULL;
                }
            }

            for(int popDest = popFim + 1; popDest < ind->solucao->machines[blocos[randBloco].machine].numTasks; popDest++){
                if(clipEN8(ind->solucao, blocos[randBloco], popSrc, popDest, blocos[randBloco].machine)){
                    auxCr = clonarCromossomo(ind, tamGenes, 1);

                    auxCr->solucao = insert(auxCr->solucao, popSrc, popDest, blocos[randBloco].machine);

                    int viavel = recalcularSolucaoInsert(auxCr, tamGenes);

                    if(!viavel){
                        liberarCromossomo(auxCr);
                        auxCr = NULL;
                        continue;
                    }

                    if(piorMakespan < auxCr->solucao->maxMakespan){
                        if(piorCr != NULL) liberarCromossomo(piorCr);
                        piorCr = auxCr;
                        piorMakespan = piorCr->solucao->maxMakespan;
                    }else{
                        liberarCromossomo(auxCr);
                    }
                    auxCr = NULL;
                }
            }
            tentativas = 0;
            caminhoCritico[randBlocoOpSrc].jobId = -1;
            c++;
        }
    }

    if(caminhoCritico != NULL){
        free(caminhoCritico);
    }
    if(blocos != NULL){
        free(blocos);
    }

    return (piorCr != NULL) ? piorCr : ind;
}

Cromossomo* BILS_N6(Cromossomo *ind, int tamGenes, float percCand){
    if(ind == NULL || tamGenes <= 0){
        printf("(BILS_N6) Erro no cromossomo ou no tamanho do genes\n");
        return NULL;
    }

    int numBlocos = 0;
    BlocoCritico *blocos = obterBlocosN67(ind->solucao->caminhoCritico, ind->solucao->tamCaminhoCritico, &numBlocos);

    if(blocos == NULL && numBlocos == INT_MAX){
        printf("(BILS_N6) Limite inferior atingido para a vizinhanca N6\n");
        return ind;
    }else if(blocos == NULL || numBlocos <= 0){
        // printf("(BILS_N6) Blocos nulos ou numero de blocos igual a 0!\n");
        free(blocos);
        return ind;
    }

    int numCandT = 0;
    for(int t = 0; t < numBlocos; t++){
        numCandT += (blocos[t].fim - blocos[t].inicio - 1);
    }
    int numCand = (numCandT * percCand < 1) ? 1 : numCandT * percCand;

    Task *caminhoCritico = calloc(ind->solucao->tamCaminhoCritico, sizeof(Task));
    for(int i = 0; i < ind->solucao->tamCaminhoCritico; i++){
        caminhoCritico[i] = clonarTask(&ind->solucao->caminhoCritico[i]);
    }
    //int idxC = 0;
    //for(int i = 0; i < numBlocos; i++){
    //    for(int j = blocos[i].inicio + 1; j < blocos[i].fim; j++){
    //        caminhoCritico[idxC] = clonarTask(&ind->solucao->caminhoCritico[j]);
    //        idxC++;
    //    }
    //}

    Cromossomo *auxCr = NULL;
    Cromossomo *melhorCr = NULL;
    int melhorMakespan = ind->solucao->maxMakespan;

    int c = 0;
    int tentativas = 0;
    int maxTentativas = numCand * 10;
    while(c < numCand && tentativas < maxTentativas){
        tentativas++;
        int randBloco = rand () % numBlocos;
        int randOpSrc = blocos[randBloco].inicio + 1 + rand() % (blocos[randBloco].fim - blocos[randBloco].inicio - 1);
        if(caminhoCritico[randOpSrc].jobId != -1){
            int popSrc = obterPosicaoNaMaquina(ind->solucao, &caminhoCritico[randOpSrc]);
            for(int opd = blocos[randBloco].inicio; opd <= blocos[randBloco].fim; opd++){
                int popDest = obterPosicaoNaMaquina(ind->solucao, &ind->solucao->caminhoCritico[opd]);
                
                if(randOpSrc != opd &&
                    clipN6(ind->solucao, blocos[randBloco], popSrc, popDest, blocos[randBloco].machine)
                    /*&& podaLimiteInferiorInsert(auxCr->solucao, popSrc, popDest, blocos[randBloco].machine, melhorMakespan)*/){

                    auxCr = clonarCromossomo(ind, tamGenes, 1);
                
                    auxCr->solucao = insert(auxCr->solucao, popSrc, popDest, blocos[randBloco].machine);

                    int viavel = recalcularSolucaoInsert(auxCr, tamGenes);

                    if(!viavel){
                        liberarCromossomo(auxCr);
                        auxCr = NULL;
                        continue;
                    }

                    if(melhorMakespan > auxCr->solucao->maxMakespan){
                        if(melhorCr != NULL) liberarCromossomo(melhorCr);
                        melhorCr = auxCr;
                        melhorMakespan = melhorCr->solucao->maxMakespan;
                    }else{
                        liberarCromossomo(auxCr);
                    }

                    auxCr = NULL;
                }
            }
            tentativas = 0;
            caminhoCritico[randOpSrc].jobId = -1;
            c++;
        }

    }
    /*
    for(int ops = blocos[randBloco].inicio + 1; ops < blocos[randBloco].fim; ops++){
        for(int opd = blocos[randBloco].inicio; opd <= blocos[randBloco].fim; opd++){
            if(ops == opd) continue;
            auxCr = clonarCromossomo(ind, tamGenes, 1);
            int pops = obterPosicaoNaMaquina(auxCr->solucao, &auxCr->solucao->caminhoCritico[ops]);
            int popd = obterPosicaoNaMaquina(auxCr->solucao, &auxCr->solucao->caminhoCritico[opd]);
            if(ops != opd &&
               clipN6(auxCr->solucao, blocos[randBloco], pops, popd, blocos[randBloco].machine) && 
               podaLimiteInferiorInsert(auxCr->solucao, pops, popd, blocos[randBloco].machine, melhorMakespan)){
                
                auxCr->solucao = insert(auxCr->solucao, pops, popd, blocos[randBloco].machine);

                int viavel = recalcularSolucaoInsert(auxCr, tamGenes);

                if(!viavel){
                    liberarConteudoCromossomo(auxCr);
                    auxCr = NULL;
                    continue;
                }

                if(melhorMakespan > auxCr->solucao->maxMakespan){
                    if(melhorCr != NULL) liberarCromossomo(melhorCr);
                    melhorCr = auxCr;
                    melhorMakespan = melhorCr->solucao->maxMakespan;
                }else{
                    liberarCromossomo(auxCr);
                }
            }else{
                liberarCromossomo(auxCr);
            }
            auxCr = NULL;
        }
    }
    */

    if(blocos != NULL){
        free(blocos);
    }
    if(caminhoCritico != NULL){
        free(caminhoCritico);
    }

    return (melhorCr != NULL) ? melhorCr : ind;
}

Cromossomo *BILS_N7(Cromossomo *ind, int tamGenes, float percCandN){
    if(ind == NULL || tamGenes <= 0){
        printf("(BILS_N7) Erro no cromossomo ou no tamanho do genes\n");
        return NULL;
    }

    int numBlocos = 0;
    BlocoCritico *blocos = obterBlocosN67(ind->solucao->caminhoCritico, ind->solucao->tamCaminhoCritico, &numBlocos);

    if(blocos == NULL && numBlocos == INT_MAX){
        printf("(BILS_N7) Limite inferior atingido para a vizinhanca N7\n");
        return ind;
    }else if(blocos == NULL || numBlocos <= 0){
        // printf("(BILS_N7) Blocos nulos ou numero de blocos igual a 0!\n");
        free(blocos);
        return ind;
    }

    int numCandT = numBlocos * 2;
    int numCand = (numCandT * percCandN < 1) ? 1 : numCandT * percCandN;

    Task *caminhoCritico = calloc(ind->solucao->tamCaminhoCritico, sizeof(Task));
    for(int i = 0; i < ind->solucao->tamCaminhoCritico; i++){
        caminhoCritico[i] = clonarTask(&ind->solucao->caminhoCritico[i]);
    }

    Cromossomo *auxCr = NULL;
    Cromossomo *melhorCr = NULL;
    int melhorMakespan = ind->solucao->maxMakespan;

    int c = 0;
    int tentativas = 0;
    int maxTentativas = numCand * 10;
    while(c < numCand && tentativas < maxTentativas){
        tentativas++;
        int randBloco = rand () % numBlocos;
        int randPos = rand () % 2;
        int randOpSrc = (randPos < 1) ? blocos[randBloco].inicio : blocos[randBloco].fim;
        if(caminhoCritico[randOpSrc].jobId != -1){
            int popSrc = obterPosicaoNaMaquina(ind->solucao, &caminhoCritico[randOpSrc]);
            for(int opd = blocos[randBloco].inicio + 1; opd < blocos[randBloco].fim; opd++){
                int popDest = obterPosicaoNaMaquina(ind->solucao, &ind->solucao->caminhoCritico[opd]);
                if(clipN7(ind->solucao, blocos[randBloco], popSrc, popDest, blocos[randBloco].machine)
                    /*&& podaLimiteInferiorInsert(auxCr->solucao, popSrc, popDest, blocos[randBloco].machine, melhorMakespan)*/){
                    auxCr = clonarCromossomo(ind, tamGenes, 1);

                    auxCr->solucao = insert(auxCr->solucao, popSrc, popDest, blocos[randBloco].machine);

                    int viavel = recalcularSolucaoInsert(auxCr, tamGenes);

                    if(!viavel){
                        liberarCromossomo(auxCr);
                        auxCr = NULL;
                        continue;
                    }

                    if(melhorMakespan > auxCr->solucao->maxMakespan){
                        if(melhorCr != NULL) liberarCromossomo(melhorCr);
                        melhorCr = auxCr;
                        melhorMakespan = melhorCr->solucao->maxMakespan;
                    }else{
                        liberarCromossomo(auxCr);
                    }

                    auxCr = NULL;
                }
            }
            tentativas = 0;
            caminhoCritico[randOpSrc].jobId = -1;
            c++;
        }
    }
    
    // int ipops = obterPosicaoNaMaquina(ind->solucao, &ind->solucao->caminhoCritico[blocos[randBloco].inicio]);
    // for(int opd = blocos[randBloco].inicio + 1; opd < blocos[randBloco].fim; opd++){
    //     auxCr = clonarCromossomo(ind, tamGenes, 1);
    //     int ipopd = obterPosicaoNaMaquina(auxCr->solucao, &auxCr->solucao->caminhoCritico[opd]);
    //     if(clipN7(auxCr->solucao, blocos[randBloco], ipops, ipopd, blocos[randBloco].machine) &&
    //        podaLimiteInferiorInsert(auxCr->solucao, ipops, ipopd, blocos[randBloco].machine, melhorMakespan)){
            
    //         auxCr->solucao = insert(auxCr->solucao, ipops, ipopd, blocos[randBloco].machine);

    //         int viavel = recalcularSolucaoInsert(auxCr, tamGenes);

    //         if(!viavel){
    //             liberarConteudoCromossomo(auxCr);
    //             auxCr = NULL;
    //             continue;
    //         }

    //         if(melhorMakespan > auxCr->solucao->maxMakespan){
    //             if(melhorCr != NULL) liberarCromossomo(melhorCr);
    //             melhorCr = auxCr;
    //             melhorMakespan = melhorCr->solucao->maxMakespan;
    //         }else{
    //             liberarCromossomo(auxCr);
    //         }
    //     }else{
    //         liberarCromossomo(auxCr);
    //     }
    //     auxCr = NULL;
    // }

    // int fpops = obterPosicaoNaMaquina(ind->solucao, &ind->solucao->caminhoCritico[blocos[randBloco].fim]);
    // for(int opd = blocos[randBloco].inicio + 1; opd < blocos[randBloco].fim; opd++){
    //     auxCr = clonarCromossomo(ind, tamGenes, 1);
    //     int fpopd = obterPosicaoNaMaquina(auxCr->solucao, &auxCr->solucao->caminhoCritico[opd]);
    //     if(clipN7(auxCr->solucao, blocos[randBloco], fpops, fpopd, blocos[randBloco].machine) &&
    //        podaLimiteInferiorInsert(auxCr->solucao, fpops, fpopd, blocos[randBloco].machine, melhorMakespan)){
            
    //         auxCr->solucao = insert(auxCr->solucao, fpops, fpopd, blocos[randBloco].machine);

    //         int viavel = recalcularSolucaoInsert(auxCr, tamGenes);

    //         if(!viavel){
    //             liberarConteudoCromossomo(auxCr);
    //             auxCr = NULL;
    //             continue;
    //         }

    //         if(melhorMakespan > auxCr->solucao->maxMakespan){
    //             if(melhorCr != NULL) liberarCromossomo(melhorCr);
    //             melhorCr = auxCr;
    //             melhorMakespan = melhorCr->solucao->maxMakespan;
    //         }else{
    //             liberarCromossomo(auxCr);
    //         }
    //     }else{
    //         liberarCromossomo(auxCr);
    //     }
    //     auxCr = NULL;
    // }

    if(blocos != NULL){
        free(blocos);
    }
    if(caminhoCritico != NULL){
        free(caminhoCritico);
    }

    return (melhorCr != NULL) ? melhorCr : ind;
}

Cromossomo* BILS_N5(Cromossomo *ind, int tamGenes, float percCandN){
    if(ind == NULL || tamGenes <= 0){
        printf("(BILS_N5) Erro no cromossomo ou no tamanho do genes\n");
        return NULL;
    }

    int numBlocos = 0;
    BlocoCritico *blocos = obterBlocos(ind->solucao->caminhoCritico, ind->solucao->tamCaminhoCritico, &numBlocos);

    if(blocos == NULL && numBlocos == INT_MAX){
        //printf("(BILS_N5) Limite inferior atingido para a vizinhanca N5\n");
        return ind;
    }else if(blocos == NULL || numBlocos <= 0){
        // printf("(BILS_N5) Blocos nulos ou numero de blocos igual a 0!\n");
        free(blocos);
        return ind;
    }

    int numCandT = numBlocos * 2;
    int numCand = (numCandT * percCandN < 1) ? 1 : numCandT * percCandN;

    Task *caminhoCritico = calloc(ind->solucao->tamCaminhoCritico, sizeof(Task));
    for(int i = 0; i < ind->solucao->tamCaminhoCritico; i++){
        caminhoCritico[i] = clonarTask(&ind->solucao->caminhoCritico[i]);
    }

    Cromossomo *auxCr = NULL;
    Cromossomo *melhorCr = NULL;
    int melhorMakespan = ind->solucao->maxMakespan;

    int c = 0;
    int tentativas = 0;
    int maxTentativas = numCand * 10;
    while(c < numCand && tentativas < maxTentativas){
        tentativas++;
        int randBloco = rand () % numBlocos;
        if(blocos[randBloco].tam == 2){
            int popSrc = obterPosicaoNaMaquina(ind->solucao, &caminhoCritico[blocos[randBloco].inicio]);
            int popDest = obterPosicaoNaMaquina(ind->solucao, &caminhoCritico[blocos[randBloco].fim]);

            if(!caminhoCritico[blocos[randBloco].inicio].jobId != -1 && !caminhoCritico[blocos[randBloco].fim].jobId != -1){
                auxCr = clonarCromossomo(ind, tamGenes, 1);

                if(clipN5(auxCr->solucao, blocos[randBloco], popSrc, popDest, blocos[randBloco].machine)){
                    auxCr->solucao = swap(auxCr->solucao, popSrc, popDest, blocos[randBloco].machine);

                    int viavel = recalcularSolucaoInsert(auxCr, tamGenes);

                    if(!viavel){
                        liberarCromossomo(auxCr);
                        auxCr = NULL;
                        continue;
                    }

                    if(melhorMakespan > auxCr->solucao->maxMakespan){
                        if(melhorCr != NULL) liberarCromossomo(melhorCr);
                        melhorCr = auxCr;
                        melhorMakespan = melhorCr->solucao->maxMakespan;
                    }else{
                        liberarCromossomo(auxCr);
                    }
                }else{
                    liberarCromossomo(auxCr);
                }
                auxCr = NULL;
            }
            caminhoCritico[blocos[randBloco].inicio].jobId = -1;
            caminhoCritico[blocos[randBloco].fim].jobId = -1;
            tentativas = 0;
        }else{
            int randPos = rand () % 2;
            int randOpSrc = (randPos < 1) ? blocos[randBloco].inicio : blocos[randBloco].fim;
            if(caminhoCritico[randOpSrc].jobId != -1){
                int popSrc = obterPosicaoNaMaquina(ind->solucao, &caminhoCritico[randOpSrc]);
                
                int popDest;
                if(randOpSrc == blocos[randBloco].inicio) popDest = obterPosicaoNaMaquina(ind->solucao, &caminhoCritico[randOpSrc + 1]);
                else popDest = obterPosicaoNaMaquina(ind->solucao, &caminhoCritico[randOpSrc - 1]);

                auxCr = clonarCromossomo(ind, tamGenes, 1);

                if(clipN5(auxCr->solucao, blocos[randBloco], popSrc, popDest, blocos[randBloco].machine)){
                    
                    auxCr->solucao = swap(auxCr->solucao, popSrc, popDest, blocos[randBloco].machine);

                    int viavel = recalcularSolucaoInsert(auxCr, tamGenes);

                    if(!viavel){
                        liberarCromossomo(auxCr);
                        auxCr = NULL;
                        continue;
                    }

                    if(melhorMakespan > auxCr->solucao->maxMakespan){
                        if(melhorCr != NULL) liberarCromossomo(melhorCr);
                        melhorCr = auxCr;
                        melhorMakespan = melhorCr->solucao->maxMakespan;
                    }else{
                        liberarCromossomo(auxCr);
                    }
                }else{
                    liberarCromossomo(auxCr);
                }
                auxCr = NULL;


            }   
            caminhoCritico[randOpSrc].jobId = -1;
        }
        tentativas = 0;
        c++;
    }

    free(blocos);
    free(caminhoCritico);

    return (melhorCr != NULL) ? melhorCr : ind;
}

int buscaN5678(Cromossomo *ind, int tamGenes, float percCandN){
    if(ind == NULL || tamGenes <= 0){
        printf("(buscaN67) Erro nos parâmetros");
        return 0;
    }

    int countRoleta = 0;
    for(int i = 0; i < 4; i++){
        if(ind->roletaN[i] == -1) countRoleta++;
    }

    if(countRoleta == 4){
        return -1;
    }

    Cromossomo *crBILS = NULL;
    int randN = rand() % 4;
    while(ind->roletaN[randN] == -1){
        randN = rand() % 4;
    }

    if(randN == 0 && ind->roletaN[randN] != -1){
        crBILS = BILS_N6(ind, tamGenes, percCandN);
        if(crBILS != ind && crBILS->solucao->maxMakespan < ind->solucao->maxMakespan){
            liberarConteudoCromossomo(ind);
            *ind = *crBILS;
            resetarRoletaN(ind);
            free(crBILS);
            return 1;
        }
        
        if(crBILS != ind) liberarCromossomo(crBILS);
        ind->roletaN[randN] = -1;
        return 0;
    }else if(randN == 1 && ind->roletaN[randN] != -1){
        crBILS = BILS_N7(ind, tamGenes, percCandN);
        if(crBILS != ind && crBILS->solucao->maxMakespan < ind->solucao->maxMakespan){
            liberarConteudoCromossomo(ind);
            *ind = *crBILS;
            resetarRoletaN(ind);
            free(crBILS);
            return 1;
        }
        if(crBILS != ind) liberarCromossomo(crBILS);
        ind->roletaN[randN] = -1;
        return 0;
    }else if(randN == 2 && ind->roletaN[randN] != -1){
        crBILS = BILS_N5(ind, tamGenes, percCandN);

        if(crBILS != ind && crBILS->solucao->maxMakespan < ind->solucao->maxMakespan){
            liberarConteudoCromossomo(ind);
            *ind = *crBILS;
            resetarRoletaN(ind);
            free(crBILS);
            return 1;
        }

        if(crBILS != ind) liberarCromossomo(crBILS);
        ind->roletaN[randN] = -1;
        return 0;
    }else if(randN == 3 && ind->roletaN[randN] != -1){
        crBILS = BILS_EN8(ind, tamGenes, percCandN);
        if(crBILS == NULL){
            return -2;
        }
        if(crBILS != ind && crBILS->solucao->maxMakespan < ind->solucao->maxMakespan){
            liberarConteudoCromossomo(ind);
            *ind = *crBILS;
            resetarRoletaN(ind);
            free(crBILS);
            return 1;
        }

        if(crBILS != ind) liberarCromossomo(crBILS);
        ind->roletaN[randN] = -1;
        return 0;
    }

    return 0;
}

int buscaBEN8(Cromossomo *ind, int tamGenes, float percCandN){
    if(ind == NULL || tamGenes <= 0 || percCandN <= 0.0){
        printf("(buscaEN8) Erro nos parâmetros");
        return 0;
    }

    Cromossomo *crBILS = NULL;

    crBILS = BILS_EN8(ind, tamGenes, percCandN);
    if(crBILS == NULL){
        return -1;
    }
    if(crBILS != ind && crBILS->solucao->maxMakespan < ind->solucao->maxMakespan){
        liberarConteudoCromossomo(ind);
        *ind = *crBILS;
        free(crBILS);
        return 1;
    }
        
    if(crBILS != ind) liberarCromossomo(crBILS);

    return 0;
}

int buscaWEN8(Cromossomo *ind, int tamGenes, float percCandN){
    if(ind == NULL || tamGenes <= 0 || percCandN <= 0.0){
        printf("(buscaEN8) Erro nos parâmetros");
        return 0;
    }

    Cromossomo *crWILS = NULL;

    crWILS = WILS_EN8(ind, tamGenes, percCandN);
    if(crWILS == NULL){
        return -1;
    }
    if(crWILS != ind){
        liberarConteudoCromossomo(ind);
        *ind = *crWILS;
        free(crWILS);
        return 1;
    }
        
    if(crWILS != ind) liberarCromossomo(crWILS);

    return 0;
}

int buscaN5(Cromossomo *ind, int tamGenes, float percCandN){
    if(ind == NULL || tamGenes <= 0 || percCandN <= 0.0){
        printf("(buscaN5) Erro nos parâmetros");
        return 0;
    }

    Cromossomo *crBILS = NULL;

    crBILS = BILS_N5(ind, tamGenes, percCandN);

    if(crBILS != ind && crBILS->solucao->maxMakespan < ind->solucao->maxMakespan){
        liberarConteudoCromossomo(ind);
        *ind = *crBILS;
        free(crBILS);
        return 1;
    }

    if(crBILS != ind) liberarCromossomo(crBILS);

    return 0;
}

Cromossomo* mutacao(Cromossomo *ind, int tamGenes){
    if(ind == NULL || tamGenes <= 0){
        printf("(mutacao) Erro no cromossomo ou no tamanho do genes\n");
        return NULL;
    }

    Cromossomo *auxCr = NULL;
    int viavel = 0;
    int tentativas = 0;
    int maxTentativas = 50;

    while(!viavel && tentativas < maxTentativas){
        tentativas++;
        int randMut = rand() % 2;

        if(randMut == 0){
            int randCC = rand() % ind->solucao->tamCaminhoCritico;
            int randOpSrc = obterPosicaoNaMaquina(ind->solucao, &ind->solucao->caminhoCritico[randCC]);
            int m = ind->solucao->caminhoCritico[randCC].machine;
            int randOpDest = rand() % ind->solucao->machines[m].numTasks;
            if(randOpDest != randOpSrc){
                auxCr = clonarCromossomo(ind, tamGenes, 1);

                auxCr->solucao = insert(auxCr->solucao, randOpSrc, randOpDest, auxCr->solucao->caminhoCritico[randCC].machine);

                int viavelI = recalcularSolucaoInsert(auxCr, tamGenes);

                if(!viavelI){
                    liberarCromossomo(auxCr);
                    auxCr = NULL;
                    continue;
                }else viavel = viavelI;
            }
        }else{
            int randCC = rand() % ind->solucao->tamCaminhoCritico;
            int randOpSrc = obterPosicaoNaMaquina(ind->solucao, &ind->solucao->caminhoCritico[randCC]);
            int m = ind->solucao->caminhoCritico[randCC].machine;
            int randOpDest = rand() % ind->solucao->machines[m].numTasks;
            if(randOpDest != randOpSrc){
                auxCr = clonarCromossomo(ind, tamGenes, 1);

                auxCr->solucao = swap(auxCr->solucao, randOpSrc, randOpDest, auxCr->solucao->caminhoCritico[randCC].machine);
                int viavelS = recalcularSolucaoInsert(auxCr, tamGenes);
                if(!viavelS){
                    liberarCromossomo(auxCr);
                    auxCr = NULL;
                    continue;
                }else viavel = viavelS;
            }
        }
    }

    return (auxCr != NULL) ? auxCr : ind;
}

Cromossomo* buscaLocalCromossomo(Cromossomo *filhos, int tamFilhos, int tamGenes, Cromossomo *individuosPop, int tamPop, float percCandN, int movWN, float percCandWN, int *flagLB){
    if(filhos == NULL || tamGenes <= 0 || tamFilhos <= 0 || individuosPop == NULL || tamPop <= 0 || percCandN < 0.0f || percCandN > 1.0f){
        printf("(buscalocalCromossomo) Erro no cromossomo ou no tamanho do genes\n");
        return NULL;
    }

    Cromossomo *auxFilhos = (Cromossomo*)malloc(tamFilhos * sizeof(Cromossomo));
    for(int i = 0; i < tamFilhos; i++){
        Cromossomo *auxC = clonarCromossomo(&filhos[i], tamGenes, 1);
        auxFilhos[i] = *auxC;
        free(auxC);
    }

    int f = 0;

    while(f < tamFilhos){
        int flagN = 1;
        int mudanca = 0;
        while(flagN != -1){
            flagN = buscaN5678(&auxFilhos[f], tamGenes, percCandN);
            if(flagN == 1) mudanca = 1;
            if(flagN == -2){
                *flagLB = 1;
                ordernarCromossomos(auxFilhos, tamFilhos);
                return auxFilhos;
            }
        }

        if(!mudanca){
            resetarRoletaN(auxFilhos);
            f++;
        }
    }

    ordernarCromossomos(auxFilhos, tamFilhos);


    Cromossomo *crWEN8 = NULL;
    int r = 0;
    int tentR = 0;
    int maxTentR = 5;
    int idxComp = (tamPop - tamFilhos - 1 < 0) ? 0 : tamPop - tamFilhos - 1;
    while(r < tamFilhos){
        tentR++;
        if(auxFilhos[r].solucao->maxMakespan >= individuosPop[idxComp].solucao->maxMakespan){
            // printf("Busca local EN8 no filho %d: %s\n", r, auxFilhos[r].solucao->maxMakespan < individuosPop[p].solucao->maxMakespan ? "Melhoria encontrada" : "Sem melhoria");
            crWEN8 = clonarCromossomo(&auxFilhos[r], tamGenes, 1);
            int flagWEN8 = 1;
            for(int wm = 0; wm < movWN; wm++){
                flagWEN8 = buscaWEN8(crWEN8, tamGenes, percCandWN);
                if(flagWEN8 == -1) break;
            }
            int mudanca = 1;
            while(mudanca){
                int flagN = 1;
                int mN = 0;
                while(flagN != -1){
                    flagN = buscaN5678(crWEN8, tamGenes, percCandN);
                    if(flagN == 1) mN = 1;
                    if(flagN == -2){
                        *flagLB = 1;
                        ordernarCromossomos(auxFilhos, tamFilhos);
                        return auxFilhos;
                    }
                }
                if(mN == 0) mudanca = 0;
            }
            if(crWEN8 != &auxFilhos[r]){
                liberarConteudoCromossomo(&auxFilhos[r]);
                auxFilhos[r] = *crWEN8;
                free(crWEN8);
            }
            auxFilhos[r].chanceR = (auxFilhos[r].chanceR + 0.001f < 0.8f) ? auxFilhos[r].chanceR + 0.001f : 0.8f;
            if(auxFilhos[r].solucao->maxMakespan < individuosPop[idxComp].solucao->maxMakespan){
                auxFilhos[r].chanceR = (auxFilhos[r].chanceR + 0.1f < 0.8f) ? auxFilhos[r].chanceR + 0.1f : 0.8f;
                r++;
                continue;
            }

            if(tentR > maxTentR){
                tentR = 0;
                r++;
                continue;
            }

            int moeda = (rand() % 2);
            if(moeda == 1){//cara
                float randChanceR = (rand() % 100) / 100.0;
                if(randChanceR < auxFilhos[r].chanceR){
                    continue;
                }else{
                    auxFilhos[r].chanceR = (auxFilhos[r].chanceR - 0.05f > 0.3f) ? auxFilhos[r].chanceR - 0.05f : 0.3f;
                    r++;
                    continue;
                }
            }else{//coroa
                float randChanceR = (rand() % 100) / 100.0;
                if(randChanceR > 1 - auxFilhos[r].chanceR){
                    continue;
                }else{
                    auxFilhos[r].chanceR = (auxFilhos[r].chanceR - 0.05f > 0.3f) ? auxFilhos[r].chanceR - 0.05f : 0.3f;
                    r++;
                    continue;
                }
            }
        }else{
            r++;
        }
    }

    ordernarCromossomos(auxFilhos, tamFilhos);

    return auxFilhos;
}

Cromossomo* algoritmoMemetico(Job *jobs, int numJobs, Machine *machines, int numMachines, int numIndividuos, int numGeracoes, float chanceDefault,
                              float percCandidatos, float percCandN, float stepN, int movWN, float percCandWN, float percRandInd, float chanceCrossover, float chanceMutacao, int intensidadeMutacao,
                              float percMutGlobal, int iterMutGlobal, float percClones, int iterResetClones, float percClonesReset, float percTorneioSub, int limiteInferior){
    
    if(jobs == NULL || numJobs <= 0 || machines == NULL || numMachines <= 0 || numIndividuos <= 1 || numGeracoes <= 0 || chanceDefault <= 0.0 || chanceDefault > 1.0 ||
       percCandidatos <= 0.000f || percCandidatos > 1.0 || percCandN <= 0.0 || percCandN > 1.0 || percRandInd <= 0.0 || percRandInd > 1.0 || chanceMutacao < 0.0 || chanceMutacao > 1.0 ||
       intensidadeMutacao < 0 || iterMutGlobal > numGeracoes || iterMutGlobal <= 0 || percCandWN <= 0 || percCandWN > 1.0 || movWN <= 0 || percClones < 0 || percClones > 1.0 ||
       iterResetClones >= numGeracoes || (iterResetClones != 0 && iterResetClones <= iterMutGlobal) || percClonesReset > percClones || percTorneioSub <= 0.0 ){
            printf("Erro na inicializacao do algoritmo memetico!\n");
            return NULL;
    }
    int numCandidatos = (int)(numIndividuos * percCandidatos);
    if(numCandidatos % 2 != 0) numCandidatos--;
    if(numCandidatos < 2) numCandidatos = 2;

    int numMaxClones = (numIndividuos * percClones < 1) ? 1 : (int)(numIndividuos * percClones);
    int numMaxClonesReset; 
    if(percClonesReset == 0.0){
        numMaxClonesReset = 0;
    }else{
        if(numIndividuos * percClonesReset < 1) numMaxClonesReset = 1;
        else numMaxClonesReset = (int)(numIndividuos * percClonesReset);
    }

    float limCross = 0.50f; // Limite de probabilidade de crossover entre POX e LOX (POX se probCross < limCross / LOX se probCross > limCross / POX e LOX se probCross = limCross)
    int indMutGlobal = (numIndividuos - (numIndividuos * percMutGlobal) < 1) ? 1 : numIndividuos - (numIndividuos * percMutGlobal);
    
    int countEstag = 0;
    int countEstagReset = 0;

    int distW = (int)(numIndividuos * percTorneioSub);

    float percCandNA = percCandN;

    /*-------------------- INICIALIZACAO DA POPULACAO --------------------*/
    Populacao *populacao = inicializarPopulacao(numIndividuos, jobs, numJobs, machines, numMachines, chanceDefault, percRandInd);

    if(limiteInferior <= 0){
        limiteInferior = calcularLimiteInferior(jobs, numJobs, numMachines);
    }

    printf("Limite inferior (LB) utilizado para parada: %d\n", limiteInferior);

    int flagLB = 0;

    int tamGenes = numJobs * numMachines; 

    for(int geracao = 0; geracao < numGeracoes; geracao++){
        for(int i = 0; i < numIndividuos; i++){

            if(populacao->individuos[i].genes == NULL){
                printf("Erro na inicializacao do individuo %d\n", i);
                return NULL;
            }

            if(populacao->individuos[i].solucao == NULL){
                populacao->individuos[i].solucao = decodificacaoGT(jobs, numJobs, machines, numMachines, &populacao->individuos[i]);
                if(populacao->individuos[i].solucao == NULL){
                    printf("Erro na decodificacao do individuo %d\n", i);
                    return NULL;
                }
            }
        }

        ordenarPopulacao(populacao);

        /*-------------------- SELECAO DE PAIS --------------------*/ 
        Cromossomo *pais = torneioBinario(populacao->individuos, tamGenes, numIndividuos, numCandidatos);
        Cromossomo *auxDir = (Cromossomo*)malloc(numCandidatos * sizeof(Cromossomo));
        Cromossomo *auxPOX = (Cromossomo*)malloc(numCandidatos * sizeof(Cromossomo));
        Cromossomo *auxLOX = (Cromossomo*)malloc(numCandidatos * sizeof(Cromossomo));
        int tamDir = 0;
        int tamPOX = 0;
        int tamLOX = 0;

        for(int px = 0; px < numCandidatos; px++){
            auxPOX[px].solucao = NULL;
        }
        for(int lx = 0; lx < numCandidatos; lx++){
            auxLOX[lx].solucao = NULL;
        }

        int *usado = (int*)calloc(numCandidatos, sizeof(int));
        int p = 0;

        while(p < numCandidatos){
            for(int i = 0; i < numCandidatos; i++){
                float randCX = (rand() % 100) / 100.0f;
                if(randCX < chanceCrossover){
                    if(!usado[i] && pais[i].solucao != NULL){
                        Cromossomo *pai1 = &pais[i];
                        usado[i] = 1;

                        int numTentativasP2 = 0;
                        int randP2 = rand() % numCandidatos;
                        while((randP2 == i || usado[randP2] || pais[randP2].solucao == NULL || verificaCloneCromossomo(pai1, &pais[randP2], tamGenes)) && numTentativasP2 < numCandidatos / 2){
                            randP2 = rand() % numCandidatos;
                            numTentativasP2++;
                        }

                        if(randP2 == i || usado[randP2] || pais[randP2].solucao == NULL){
                            for(int k = 0; k < numCandidatos; k++){
                                if(k != i && !usado[k] && pais[k].solucao != NULL){
                                    randP2 = k;
                                    break;
                                }
                            }
                        }

                        Cromossomo *pai2 = &pais[randP2];
                        usado[randP2] = 1;

                        float probCross = (float)(rand() % 101) / 100.0f;

                        if(probCross < limCross){
                            Cromossomo *filho1 = crossoverPOX(pai1, pai2, jobs, numJobs, machines, numMachines);
                            Cromossomo *filho2 = crossoverPOX(pai2, pai1, jobs, numJobs, machines, numMachines);
                            filho1->solucao = decodificacaoGT(jobs, numJobs, machines, numMachines, filho1);
                            filho2->solucao = decodificacaoGT(jobs, numJobs, machines, numMachines, filho2);
                        
                            auxPOX[tamPOX++] = *filho1;
                            free(filho1);
                            auxPOX[tamPOX++] = *filho2;
                            free(filho2);
                        }else if(probCross > limCross){
                            Cromossomo *filho1 = crossoverLOX(pai1, pai2, jobs, numJobs, machines, numMachines);
                            Cromossomo *filho2 = crossoverLOX(pai2, pai1, jobs, numJobs, machines, numMachines);
                            filho1->solucao = decodificacaoGT(jobs, numJobs, machines, numMachines, filho1);
                            filho2->solucao = decodificacaoGT(jobs, numJobs, machines, numMachines, filho2);
                        
                            auxLOX[tamLOX++] = *filho1;
                            free(filho1);
                            auxLOX[tamLOX++] = *filho2;
                            free(filho2);
                        }else{// probCross == limCross
                            Cromossomo *filho1 = crossoverPOX(pai1, pai2, jobs, numJobs, machines, numMachines);
                            Cromossomo *filho2 = crossoverLOX(pai2, pai1, jobs, numJobs, machines, numMachines);
                            filho1->solucao = decodificacaoGT(jobs, numJobs, machines, numMachines, filho1);
                            filho2->solucao = decodificacaoGT(jobs, numJobs, machines, numMachines, filho2);
                            auxPOX[tamPOX++] = *filho1;
                            free(filho1);
                            auxLOX[tamLOX++] = *filho2;
                            free(filho2);
                        }

                        p += 2;
                    }
                }else{
                    if(!usado[i] && pais[i].solucao != NULL){
                        Cromossomo *filho1 = clonarCromossomo(&pais[i], tamGenes, 1);
                        usado[i] = 1;
                        if(filho1->solucao == NULL){
                             filho1->solucao = decodificacaoGT(jobs, numJobs, machines, numMachines, filho1);
                        }

                        int numTentativasP2 = 0;
                        int randP2 = rand() % numCandidatos;
                        while((randP2 == i || usado[randP2] || pais[randP2].solucao == NULL || verificaCloneCromossomo(filho1, &pais[randP2], tamGenes)) && numTentativasP2 < numCandidatos / 2){
                            randP2 = rand() % numCandidatos;
                            numTentativasP2++;
                        }

                        if(randP2 == i || usado[randP2] || pais[randP2].solucao == NULL){
                            for(int k = 0; k < numCandidatos; k++){
                                if(k != i && !usado[k] && pais[k].solucao != NULL){
                                    randP2 = k;
                                    break;
                                }
                            }
                        }

                        Cromossomo *filho2 = clonarCromossomo(&pais[randP2], tamGenes, 1);
                        usado[randP2] = 1;
                        if(filho2->solucao == NULL){
                             filho2->solucao = decodificacaoGT(jobs, numJobs, machines, numMachines, filho2);
                        }

                        auxDir[tamDir++] = *filho1;
                        auxDir[tamDir++] = *filho2;
                        free(filho1);
                        free(filho2);

                        p += 2;
                    }
                }
            }
        }
        free(usado);

        if((tamDir + tamPOX + tamLOX) != numCandidatos){
            printf("Erro no Crossover dos candidatos \n");
            return NULL;
        }

        if(tamPOX > 0) ordernarCromossomos(auxPOX, tamPOX);

        if(tamLOX > 0) ordernarCromossomos(auxLOX, tamLOX);
    
        int countPOX = 0;
        int countLOX = 0;
        int countEmp = 0;

        if(tamPOX > 0 && tamLOX > 0){
            int minTam = (tamPOX <= tamLOX) ? tamPOX : tamLOX;
            for(int i = 0; i < minTam; i++){
                if(auxPOX[i].solucao->maxMakespan > auxLOX[i].solucao->maxMakespan) countLOX++;
                else if(auxPOX[i].solucao->maxMakespan < auxLOX[i].solucao->maxMakespan) countPOX++;
                else countEmp++;
            }
        }

        if(countLOX != 0 && limCross + 0.01 < 0.8 && countPOX > countLOX) limCross += 0.01;
        else if(countPOX != 0 && limCross - 0.01 > 0.2 && countPOX < countLOX) limCross -= 0.01;

        int tamFilhos = tamDir + tamPOX + tamLOX;

        // printf("[Geracao %d] Total de filhos: %d     | Filhos: (POX: %d | LOX: %d)\n", geracao, tamFilhos, tamPOX, tamLOX);
        // printf("[Geracao %d] Limiar Crossover: %.2f  | Melhor: (POX: %d | LOX: %d) | Empate: %d \n", geracao, limCross, countPOX, countLOX, countEmp);

        Cromossomo *filhos = (Cromossomo*)malloc(tamFilhos * sizeof(Cromossomo));

        int f = 0;
        for(int d = 0; d < tamDir; d++){
            filhos[f] = auxDir[d];
            f++;
        }
        for(int i = 0; i < tamPOX; i++){
            filhos[f] = auxPOX[i];
            f++;
        }
        for(int j = 0; j < tamLOX; j++){
            filhos[f] = auxLOX[j];
            f++;
        }

        ordernarCromossomos(filhos, tamFilhos);

        free(auxDir);
        free(auxPOX);
        free(auxLOX);

        /*-------------------- MUTACAO ALEATORIA --------------------*/
        for(int m = 0; m < tamFilhos; m++){
            if(!verificaCloneCromossomoPop(populacao->individuos, numIndividuos, &filhos[m], tamGenes)){
                Cromossomo *auxM = mutacao(&filhos[m], tamGenes);
                if(auxM != NULL && auxM != &filhos[m]){
                    liberarConteudoCromossomo(&filhos[m]);
                    filhos[m] = *auxM;
                    free(auxM);
                    continue;
                }
            }
            float randM = (rand() % 100) / 100.0f;
            if(randM < chanceMutacao){
                Cromossomo *auxM = mutacao(&filhos[m], tamGenes);
                if(auxM != NULL && auxM != &filhos[m]){
                    liberarConteudoCromossomo(&filhos[m]);
                    filhos[m] = *auxM;
                    free(auxM);    
                }
            }
        }

        /*-------------------- BUSCA LOCAL --------------------*/
        Cromossomo *oldFilhos = filhos;
        filhos = buscaLocalCromossomo(oldFilhos, tamFilhos, tamGenes, populacao->individuos, numIndividuos, percCandNA, movWN, percCandWN, &flagLB);
        for(int i = 0; i < tamFilhos; i++){
            liberarConteudoCromossomo(&oldFilhos[i]);
        }
        free(oldFilhos);

        // int pontUltSub = numIndividuos - numCandidatos;
        //
        // for(int i = 0; i < tamFilhos; i++){
        //     if(!verMaxCloneCromossomoPop(populacao->individuos, numIndividuos, &filhos[i], tamGenes, numMaxClones)){
        //         liberarConteudoCromossomo(&filhos[i]);
        //         continue;
        //     }
        //     int inserido = 0;
        //     for(int j = pontUltSub; j < numIndividuos; j++){
        //         if(filhos[i].solucao->maxMakespan < populacao->individuos[j].solucao->maxMakespan){
        //             liberarConteudoCromossomo(&populacao->individuos[numIndividuos - 1]);
        //             for(int k = numIndividuos - 1; k > j; k--){
        //                 populacao->individuos[k] = populacao->individuos[k - 1];
        //             }
        //             populacao->individuos[j] = filhos[i];
        //             pontUltSub = j + 1;
        //             inserido = 1;
        //             break;
        //         }
        //     }
        //     if(!inserido){
        //         liberarConteudoCromossomo(&filhos[i]);
        //     }
        // }

        torneioRT(populacao->individuos, filhos, tamGenes, numIndividuos, numCandidatos, distW, numMaxClones);
        
        free(filhos);
        free(pais);

        ordenarPopulacao(populacao);

        if(populacao->melhorSolucao != NULL && populacao->individuos[0].solucao->maxMakespan == populacao->melhorSolucao->solucao->maxMakespan){
            countEstag++;
            countEstagReset++;
            if(stepN > 0){
                percCandNA = (percCandNA + stepN < 1) ? percCandNA + stepN : 1;
            }else{
                percCandNA = (percCandNA + stepN > 0.3) ? percCandNA + stepN : 0.3; 
            }
        }

        if(populacao->melhorSolucao == NULL || populacao->individuos[0].solucao->maxMakespan < populacao->melhorSolucao->solucao->maxMakespan){
            liberarCromossomo(populacao->melhorSolucao);
            populacao->melhorSolucao = clonarCromossomo(&populacao->individuos[0], tamGenes, 1);
            printf("[Geracao %d] Melhora encontrada: %d\n", geracao, populacao->melhorSolucao->solucao->maxMakespan);
            countEstag = 0;
            countEstagReset = 0;
            percCandNA = percCandN;
        }

        if(flagLB == 1){
            return populacao->melhorSolucao;
        }

        if(countEstag >= iterMutGlobal){
            printf("[Geracao %d] ==== Mutacao global aplicada | Intensidade: %d ====\n", geracao, intensidadeMutacao);
            for(int intensidade = 0; intensidade < intensidadeMutacao; intensidade++){
                for(int m = numIndividuos - 1; m > indMutGlobal; m--){
                    Cromossomo *auxMG = mutacao(&populacao->individuos[m], tamGenes);
                    
                    if(auxMG != &populacao->individuos[m]){
                        liberarConteudoCromossomo(&populacao->individuos[m]);
                        populacao->individuos[m] = *auxMG;
                        free(auxMG);
                    }
                }
            }

            if(stepN != 0 && iterResetClones > 0) percCandNA = percCandNA - (percCandNA * 0.2);
            else percCandNA = percCandN;
            countEstag = 0;
        }

        if(iterResetClones > 0 && countEstag > 0){
            if(countEstagReset >= iterResetClones){
                printf("[Geracao %d] ==== Reset global nos clones aplicada | Clones maximos aceitos no reset: %d ====\n", geracao, numMaxClonesReset);
                for(int u = numIndividuos - 1; u > 0; u--){
                    if(!verMaxCloneCromossomoPop(populacao->individuos, numIndividuos, &populacao->individuos[u], tamGenes, numMaxClonesReset)){
                        Cromossomo *auxRG = inicializarCromossomoTopSPTTWKR(jobs, numJobs, machines, numMachines);
                        if(auxRG == NULL){
                            printf("Erro ao inicializar individuo auxRG no reset global\n");
                            continue;
                        }
                        auxRG->solucao = decodificacaoGT(jobs, numJobs, machines, numMachines, auxRG);
                        if(auxRG->solucao == NULL){
                            printf("Erro na decodificacao do individuo auxRG\n");
                            liberarCromossomo(auxRG);
                            continue;
                        }
                        
                        liberarConteudoCromossomo(&populacao->individuos[u]);
                        populacao->individuos[u] = *auxRG;
                        free(auxRG);

                    }
                }
                percCandNA = percCandN;
                countEstagReset = 0;
            }
        }

        ordenarPopulacao(populacao);

        if(limiteInferior > 0 && populacao->individuos[0].solucao->maxMakespan <= limiteInferior){
            printf("[Geracao %d] Limite inferior (%d) atingido! Melhor makespan: %d. Encerrando.\n",
                   geracao, limiteInferior, populacao->individuos[0].solucao->maxMakespan);
            break;
        }

        // int *maskGenes = caminhoCriticoGenes(&populacao->individuos[0], tamGenes);
        // printf("[Geracao %d] Caminho Critico Genes do melhor individuo:", geracao);
        // printCaminhoCriticoGenes(populacao->individuos[0].genes, maskGenes, tamGenes);
        // printf("\n");
        // free(maskGenes);

        // printf("[Geracao %d] Melhor Makespan:     %d\n", geracao, populacao->melhorSolucao->solucao->maxMakespan);
        // printf("[Geracao %d] Melhor Makespan Ind: %d\n", geracao, populacao->individuos[0].solucao->maxMakespan);
        // printf("[Geracao %d] ChanceR: %.2f\n", geracao, populacao->individuos[0].chanceR);
        // printf("\n");
    }

    Cromossomo *melhorCromossomo = clonarCromossomo(populacao->melhorSolucao, tamGenes, 1);
    
    liberarPopulacao(populacao);
    
    printf("\nProcessamento do Algoritmo concluido!\n");
    return melhorCromossomo;
}

int main (int argc, char *argv[]){
    
    clock_t inicio = clock();
    srand(time(NULL));

    if(argc < 19) {
        printf("Uso incorreto!\n");
        printf("Sintaxe esperada: %s <caminho_do_arquivo> <caminho_saida> <numero_de_iteracoes> <tamanho_da_populacao> <percentual_de_candidatos> <percentual_de_candidatos_N> <step_de_candidatos_N> <numero_de_movimentos_ruins> <percentual_de_candidatos_WEN8> <percentual_de_individuos_aleatorios> <chance_de_mutacao> <intensidade da mutacao global> <percentual_da_populacao_mutacao_global> <iteracoes_para_mutacao_global> <percentual_de_clones_na_populacao> <iteracoes_para_reset_global_de_clone> <percentual_de_clones_resetados_na_populacao> <percentual_da_populacao_participante_da_subs>\n", argv[0]);
        return 1;
    }

    int numJobs = 0;
    int numMachines = 0;
    Job *jobs = NULL;
    Machine *machines = NULL;

    char *caminho_arquivo = argv[1];

    iniciarInstancias(caminho_arquivo, &numJobs, &numMachines, &jobs, &machines);

    if(jobs == NULL) {
        return 1;
    }

    //printJobs(jobs, numJobs, numMachines);
    char *iterC;
    long iterL = strtol(argv[3], &iterC, 10);
    int iter = (int)iterL;
    
    char *indC;
    long indL = strtol(argv[4], &indC, 10);
    int ind = (int)indL;

    char *percCandC;
    float percCandF = strtof(argv[5], &percCandC);
    float percCand = percCandF / 100.0f;

    char *percCandNC;
    float percCandNF = strtof(argv[6], &percCandNC);
    float percCandN = percCandNF / 100.0f;

    char *stepNC;
    float stepNF = strtof(argv[7], &stepNC);
    float stepN = stepNF / 100.0f;

    char *movWNC;
    long movWNL = strtol(argv[8], &movWNC, 10);
    int movWN = (int)movWNL;

    char *percCandWNC;
    float percCandWNF = strtof(argv[9], &percCandWNC);
    float percCandWN = percCandWNF / 100.0f;
    
    char *percRandIndC;
    float percRandIndF = strtof(argv[10], &percRandIndC);
    float percRandInd = percRandIndF / 100.0f;

    char *chanceCrossoverC;
    float chanceCrossoverF = strtof(argv[11], &chanceCrossoverC);
    float chanceCrossover = chanceCrossoverF / 100.0f;

    char *chanceMutC;
    float chanceMutF = strtof(argv[12], &chanceMutC);
    float chanceMut = chanceMutF / 100.0;

    char *intensidadeMutC;
    long intensidadeMutL = strtol(argv[13], &intensidadeMutC, 10);
    int intensidadeMut = (int)intensidadeMutL;

    char *percMutGlobalC;
    float percMutGlobalF = strtof(argv[14], &percMutGlobalC);
    float percMutGlobal = percMutGlobalF / 100.0;

    char *iterMutGlobalC;
    long iterMutGlobalL = strtol(argv[15], &iterMutGlobalC, 10);
    int iterMutGlobal = (int)iterMutGlobalL;

    char *percClonesC;
    float percClonesF = strtof(argv[16], &percClonesC);
    float percClones = percClonesF / 100.0;

    char *iterResetClonesC;
    long iterResetClonesL = strtol(argv[17], &iterResetClonesC, 10);
    int iterResetClones = (int)iterResetClonesL;

    char *percClonesResetC;
    float percClonesResetF = strtof(argv[18], &percClonesResetC);
    float percClonesReset = percClonesResetF / 100.0;

    char *percTorneioSubC;
    float percTorneioSubF = strtof(argv[19], &percTorneioSubC);
    float percTorneioSub = percTorneioSubF / 100.0;

    int limiteInferior = (argc > 20) ? (int)strtol(argv[20], NULL, 10) : 0;

    Cromossomo *cromossomo = algoritmoMemetico(jobs, numJobs, machines, numMachines, ind, iter, 0.5, percCand, percCandN, stepN, 
                                               movWN, percCandWN, percRandInd, chanceCrossover, chanceMut, intensidadeMut, percMutGlobal, iterMutGlobal, 
                                               percClones, iterResetClones, percClonesReset, percTorneioSub, limiteInferior);
    Solution *solution = clonarSolution(cromossomo->solucao);
    //printMachines(result, numMachines);

    printf("Makespan decodificado via Algoritmo Memetico (Crossover): %d\n", solution->maxMakespan);
    printCaminhoCritico(solution->caminhoCritico, solution->tamCaminhoCritico, solution->maxMakespan);

    //unsigned int seed = (unsigned int)time(NULL);

    clock_t fim = clock();
    double tempo_execucao = ((double)(fim - inicio)) / CLOCKS_PER_SEC;
    printf("Tempo de execucao: %.6f segundos\n", tempo_execucao);

    char *caminho_saida = argv[2];
    salvarExecucaoToFile(
        caminho_saida,
        argv[1],          // caminho da instancia
        cromossomo,
        tempo_execucao,
        ind, iter, 0.5f, percCand, percCandN, stepN,
        movWN, percCandWN, percRandInd, chanceCrossover, chanceMut,
        intensidadeMut, percMutGlobal, iterMutGlobal, percClones,
        iterResetClones, percClonesReset, percTorneioSub, limiteInferior
    );

    if(solution != NULL){
        liberarSolucao(solution);
    }
    if(cromossomo != NULL){
        liberarCromossomo(cromossomo);
    }

    return 0;
}