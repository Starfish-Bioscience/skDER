/*
AUTHOR - Rauf Salamzade
DATE - 07/23/2023
PROGRAM NAME - skDERcore.cpp
DESCRIPTION - Core program of skDER to dereplicate genomes.
MODIFIED - 2026-01 - Added support for multiple scoring modes (original, drep, hybrid)
*/

#include <sys/resource.h>
#include <iostream>
#include <algorithm>
#include <fstream>
#include <string>
#include <sstream>
#include <vector>
#include <set>
#include <map>
#include <math.h>
#include <cstring>
using namespace std;

string delim = "\t";

/*
Taken from Arafat Hasan's response on StackOverflow:
https://stackoverflow.com/questions/14265581/parse-split-a-string-in-c-using-string-delimiter-standard-c
*/
// for string delimiter
vector<string> split (string s, string delimiter) {
    size_t pos_start = 0, pos_end, delim_len = delimiter.length();
    string token;
    vector<string> res;

    while ((pos_end = s.find (delimiter, pos_start)) != string::npos) {
        token = s.substr (pos_start, pos_end - pos_start);
        pos_start = pos_end + delim_len;
        res.push_back (token);
    }

    res.push_back (s.substr (pos_start));
    return res;
}

// Extract basename from full path
string get_basename(const string& path) {
    size_t pos = path.find_last_of("/\\");
    if (pos != string::npos) {
        return path.substr(pos + 1);
    }
    return path;
}

// Structure to hold genome quality info
struct GenomeQuality {
    double completeness;
    double contamination;
    int num_contigs;
    long num_ambiguous_bases;
};

// Calculate score based on scoring mode
double calculate_score(string genome, int n50, int connectivity,
                       string scoring_mode,
                       map<string, GenomeQuality>& quality_dict,
                       double comW, double conW, double n50W) {

    if (scoring_mode == "original") {
        return (double)n50 * (double)connectivity;
    }

    // For drep, hybrid and parks2020_reduced modes, extract basename to lookup in quality_dict
    string genome_basename = get_basename(genome);

    if (scoring_mode == "drep") {
        GenomeQuality q = quality_dict[genome_basename];
        double score = (q.completeness * comW) - (q.contamination * conW);
        if (n50 > 0) {
            score += log10((double)n50) * n50W;
        }
        return score;
    }
    else if (scoring_mode == "hybrid") {
        GenomeQuality q = quality_dict[genome_basename];
        // Hybrid: quality metrics + connectivity-weighted N50
        double quality_score = (q.completeness * comW) - (q.contamination * conW);
        double connectivity_score = (double)n50 * (double)connectivity * 1e-6;  // Scale factor
        return quality_score + connectivity_score;
    }
    else if (scoring_mode == "parks2020_reduced") {
        GenomeQuality q = quality_dict[genome_basename];
        // Parks et al. 2020 / CoverM galah formula:
        // Score = Completeness - 5*Contamination - 5*(num_contigs/100) - 5*(num_ambiguous_bases/100000)
        double score = q.completeness - 5.0 * q.contamination
                     - 5.0 * ((double)q.num_contigs / 100.0)
                     - 5.0 * ((double)q.num_ambiguous_bases / 100000.0);
        return score;
    }

    // Default to original if unknown mode
    return (double)n50 * (double)connectivity;
}

int main (int argc, char* argv[]) {
    if ( argv[1]==NULL || (argv[1][0]=='-' && argv[1][1]=='h') || (argv[1][0]=='-' && argv[1][1]=='-' && argv[1][2]=='h') ) {
        cout << "Usage:" << endl;
        cout << "skDERcore <skani_file> <n50_file> <min_ANI> <min_AF> <max_AF_diff> [scoring_mode genome_info_file comW conW n50W]" << endl;
        cout << endl;
        cout << "Scoring modes:" << endl;
        cout << "  original (default)   - N50 x Connectivity" << endl;
        cout << "  drep                 - dRep formula with quality metrics" << endl;
        cout << "  hybrid               - Quality metrics + N50 x Connectivity" << endl;
        cout << "  parks2020_reduced    - Parks et al. 2020 formula (CoverM/galah)" << endl;
        return 0;
    }
    else {
        /*
        Parse cutoff as float
        */
        double min_ani;
        sscanf(argv[3],"%lf",&min_ani);
        double min_af;
        sscanf(argv[4],"%lf",&min_af);
        double max_af_difference;
        sscanf(argv[5],"%lf",&max_af_difference);

        // Parse scoring mode and weights (new in v1.4.0)
        string scoring_mode = "original";
        string genome_info_file = "";
        double comW = 1.0, conW = 5.0, n50W = 0.5;

        if (argc > 6) {
            scoring_mode = argv[6];
            if (argc > 7) genome_info_file = argv[7];
            if (argc > 8) sscanf(argv[8], "%lf", &comW);
            if (argc > 9) sscanf(argv[9], "%lf", &conW);
            if (argc > 10) sscanf(argv[10], "%lf", &n50W);
        }

        // Parse genome quality info if needed (like dRep --genomeInfo)
        // Format: CSV or TSV with header line - columns accessed by name, not position
        // Required columns: genome, completeness, contamination
        // Optional columns for parks2020_reduced: num_contigs, num_ambiguous_bases
        map<string, GenomeQuality> quality_dict;
        if (scoring_mode != "original" && !genome_info_file.empty()) {
            ifstream ginfo_file;
            ginfo_file.open(genome_info_file);
            if (ginfo_file.is_open()) {
                string line;
                vector<string> v;
                string current_delim = delim;

                // Read header line to get column indices
                getline(ginfo_file, line);
                // Detect delimiter (try tab first, then comma)
                v = split(line, delim);
                if (v.size() < 3) {
                    v = split(line, ",");
                    current_delim = ",";
                }

                // Find column indices by name (like pandas does)
                int genome_idx = -1, comp_idx = -1, cont_idx = -1;
                int num_contigs_idx = -1, num_ambiguous_idx = -1;
                for (size_t i = 0; i < v.size(); i++) {
                    if (v[i] == "genome") genome_idx = i;
                    else if (v[i] == "completeness") comp_idx = i;
                    else if (v[i] == "contamination") cont_idx = i;
                    else if (v[i] == "num_contigs") num_contigs_idx = i;
                    else if (v[i] == "num_ambiguous_bases") num_ambiguous_idx = i;
                }

                // Validate required columns exist
                if (genome_idx < 0 || comp_idx < 0 || cont_idx < 0) {
                    cerr << "ERROR: genome_info file missing required columns (genome, completeness, contamination)" << endl;
                    return 1;
                }

                // For parks2020_reduced, we need num_contigs and num_ambiguous_bases
                if (scoring_mode == "parks2020_reduced" && (num_contigs_idx < 0 || num_ambiguous_idx < 0)) {
                    cerr << "ERROR: parks2020_reduced mode requires num_contigs and num_ambiguous_bases columns in genome_info file" << endl;
                    return 1;
                }

                // Read data lines
                while (ginfo_file.good()) {
                    getline(ginfo_file, line);
                    if (!line.empty()) {
                        v = split(line, current_delim);
                        if ((int)v.size() > max({genome_idx, comp_idx, cont_idx})) {
                            GenomeQuality q;
                            q.completeness = stod(v[comp_idx]);
                            q.contamination = stod(v[cont_idx]);
                            q.num_contigs = (num_contigs_idx >= 0 && (int)v.size() > num_contigs_idx) ? stoi(v[num_contigs_idx]) : 0;
                            q.num_ambiguous_bases = (num_ambiguous_idx >= 0 && (int)v.size() > num_ambiguous_idx) ? stol(v[num_ambiguous_idx]) : 0;
                            quality_dict[v[genome_idx]] = q;
                        }
                    }
                }
                ginfo_file.close();
            } else {
                cerr << "ERROR: Unable to open genome info file " + genome_info_file << endl;
                return 1;
            }
        }

        /*
        First pass through skani edge file to assess connectivity of each genome.
        */
        string line, query, subject;
        int line_count_1 = 0;
        double ani, af_query, af_subject, delta_af;
        int split_counter;
        map<string, int> connectivity_dictionary;
        vector<string> v;
        ifstream input_file;
        input_file.open (argv[1]);
        if (input_file.is_open()) {
            while (input_file.good()) {
                getline (input_file,line);
                if (!line.empty() and line_count_1 > 0) {
                    split_counter = 0;
                    v = split (line, delim);
                    for (auto i : v) {
                        if (split_counter == 0) {
                            query = i;
                        }
                        else if (split_counter == 1) {
                            subject = i;
                        }
                        else if (split_counter == 2) {
                            ani = stod(i);
                        }
                        else if (split_counter == 3) {
                            af_query = stod(i);
                        }
                        else if (split_counter == 4) {
                            af_subject = stod(i);
                        }
                        split_counter++;
                    }
                    if ((ani >= min_ani) && (af_query >= min_af || af_subject >= min_af)) {
                        connectivity_dictionary[query]++;
                        connectivity_dictionary[subject]++;
                    }
                }
                line_count_1++;
            }
        } else {
  	        cout << "ERROR: Unable to open file " + (string)argv[1] << endl;
        }
        input_file.close();

        /*
        Parse N50 statistics per assembly.
        */
        map<string, int> n50_dictionary;
        int n50_val;
	    string sample;
        input_file.open (argv[2]);
        if (input_file.is_open()) {
            while (input_file.good()) {
                getline (input_file,line);
                if (!line.empty()) {
                    split_counter = 0;
                    v = split (line, delim);
                    for (auto i : v) {
                        if (split_counter == 0) {
                            sample = i;
                        }
                        else if (split_counter == 1) {
                            n50_val = stoi(i);
                        }
                        split_counter++;
                    }
                    n50_dictionary[sample] = n50_val;
                }
            }
        } else {
  	        cout << "ERROR: Unable to open file " + (string)argv[1] << endl;
        }
        input_file.close();

        /*
        Second pass to actually perform dereplication.
        */
        input_file.open (argv[1]);
        set<string> redundancy_set;
        int line_count_2 = 0;
        map<string, double> reference_score;
        double query_score, subject_score;
        if (input_file.is_open()) {
            while (input_file.good()) {
                getline (input_file,line);
                if (!line.empty() && line_count_2 > 0) {
                    split_counter = 0;
                    v = split (line, delim);
                    for (auto i : v) {
                        if (split_counter == 0) {
                            query = i;
                        }
                        else if (split_counter == 1) {
                            subject = i;
                        }
                        else if (split_counter == 2) {
                            ani = stod(i);
                        }
                        else if (split_counter == 3) {
                            af_query = stod(i);
                        }
                        else if (split_counter == 4) {
                            af_subject = stod(i);
                        }
                        split_counter++;
                    }
                    if ((ani >= min_ani) && (af_query >= min_af || af_subject >=  min_af)) {
                        delta_af = af_query - af_subject;
                        if (delta_af <= max_af_difference) {
                            if (af_query > af_subject) {
                                redundancy_set.insert(query);
                            } else {
                                redundancy_set.insert(subject);
                            }
                        } else {
                            // Calculate scores using the appropriate scoring mode
                            query_score = calculate_score(query, n50_dictionary[query],
                                                         connectivity_dictionary[query],
                                                         scoring_mode, quality_dict,
                                                         comW, conW, n50W);
                            subject_score = calculate_score(subject, n50_dictionary[subject],
                                                           connectivity_dictionary[subject],
                                                           scoring_mode, quality_dict,
                                                           comW, conW, n50W);
                            if (query_score >= subject_score) {
                                redundancy_set.insert(subject);
                            } else {
                                redundancy_set.insert(query);
                            }
                        }
                    }
                }
                line_count_2++;
            }
        } else {
  	        cout << "ERROR: Unable to open file " + (string)argv[1] << endl;
        }
        input_file.close();

        /*
        Parse N50 file to see if they are redundancy set.
        */
        input_file.open (argv[2]);
        if (input_file.is_open()) {
            while (input_file.good()) {
                getline (input_file,line);
                if (!line.empty()) {
                    split_counter = 0;
                    v = split (line, delim);
                    for (auto i : v) {
                        if (split_counter == 0) {
                            sample = i;
                        }
                    	split_counter++;
		    }
                    if (!redundancy_set.count(sample)) {
                        cout << sample << endl;
                    }

                }
            }
        } else {
  	        cout << "ERROR: Unable to open file " + (string)argv[1] << endl;
        }
        input_file.close();

        return 0;
    }
}
