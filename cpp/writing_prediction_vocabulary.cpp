#include "inde/persistence/project_database_repository.hpp"
#include "inde/ui/writing_workspace.hpp"
namespace inde::ui {
prediction::VocabularyRequest
WritingWorkspace::prediction_vocabulary_request() {
  prediction::VocabularyRequest request;
  if (!service_.current())
    return request;
  request.project_id = service_.current()->manifest().project_id;
  request.database = persistence::ProjectDatabaseRepository::database_path(
      service_.current()->path());
  request.stamp = prediction::vocabulary_stamp(request.database);
  if (prediction_dictionary_provider_)
    request.dictionary = prediction_dictionary_provider_();
  return request;
}
std::string WritingWorkspace::prediction_vocabulary_token() {
  const auto request = prediction_vocabulary_request();
  return request.project_id + ":" + request.stamp + ":" +
         request.dictionary.revision;
}
} // namespace inde::ui
